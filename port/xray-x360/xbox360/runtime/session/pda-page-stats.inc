// Read the same statistics service used by the title's GlobalMemoryStatus.
// The 104-byte ABI has a title and a system section. Page counters use 4 KiB.
namespace pda_pages {
    struct Section {
        DWORD available, virtual_size, reserved_bytes, physical, pool, stack;
        DWORD image, heap, virtual_pages, tables, cache;
    };
    struct Statistics { DWORD size, total, kernel; Section title, system; DWORD highest; };
    typedef char CheckStatisticsSize[sizeof(Statistics)==104 ? 1 : -1];
    extern "C" DWORD WINAPI MmQueryStatistics(Statistics*);
    #include "pcm-pages.inc"
    struct Sample {
        Statistics mm;
        DWORD status, free_before, free_after, sdk, unknown, cache_limit;
        DWORD frame, seq, pcm;
        int step;
        const char* phase;
        char name[96];
    };
    static Sample pending[192];
    static DWORD thread, count, sequence, dropped;
    static int step=-1;
    static bool started, detail;

    static void take(const char* phase, const char* name) {
        if (GetCurrentThreadId()!=thread) return;
        if (count==_countof(pending)) { ++dropped; return; }
        Sample& s=pending[count++];
        s.seq=++sequence; s.step=step; s.frame=Device.dwFrame;
        s.phase=phase;
        strncpy_s(s.name,sizeof(s.name),name ? name : "-",_TRUNCATE);
        MEMORYSTATUS available={sizeof(available)};
        GlobalMemoryStatus(&available); s.free_before=available.dwAvailPhys;
        ZeroMemory(&s.mm,sizeof(s.mm)); s.mm.size=sizeof(s.mm);
        s.status=MmQueryStatistics(&s.mm);
        s.pcm=pcm_checkpoint();
        sdk_memory::Snapshot owners;
        sdk_memory::snapshot(owners);
        s.sdk=owners.physical_excess; s.unknown=owners.physical_unknown;
        for(unsigned n=0;n<sdk_memory::Families;++n) s.sdk+=owners.owners[n][1].bytes;
        s.cache_limit=XGetFileCacheSize();
        GlobalMemoryStatus(&available); s.free_after=available.dwAvailPhys;
    }

    // Keep synchronous USB writes outside the measured UI action and its first rendered frame.
    static bool flush() {
        if (!pcm_flush()) return false;
        if (!count) return !dropped;
        HANDLE file=CreateFileA("game:\\session_pda_pages.log",GENERIC_WRITE,FILE_SHARE_READ,NULL,
            started ? OPEN_EXISTING : CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        if (file==INVALID_HANDLE_VALUE) return false;
        bool ok=SetFilePointer(file,0,NULL,FILE_END)!=INVALID_SET_FILE_POINTER;
        for (DWORD i=0;ok && i<count;++i) {
            const Sample& s=pending[i];
            char msg[1100];
            const Section& t=s.mm.title; const Section& y=s.mm.system;
            const int length=sprintf_s(msg,sizeof(msg),
                "PAGE seq=%u step=%d frame=%u phase=%s name=%s status=%08x size=%u total=%u kernel=%u "
                "free_before=%u free_after=%u sdk=%u unknown=%u limit=%u "
                "title=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u system=%u,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u dropped=%u pcm=%u\r\n",
                s.seq,s.step,s.frame,s.phase,s.name,s.status,s.mm.size,s.mm.total,s.mm.kernel,
                s.free_before,s.free_after,s.sdk,s.unknown,s.cache_limit,
                t.available,t.virtual_size,t.reserved_bytes,t.physical,t.pool,t.stack,t.image,t.heap,t.virtual_pages,t.tables,t.cache,
                y.available,y.virtual_size,y.reserved_bytes,y.physical,y.pool,y.stack,y.image,y.heap,y.virtual_pages,y.tables,y.cache,dropped,s.pcm);
            DWORD written=0;
            ok=length>0 && WriteFile(file,msg,DWORD(length),&written,NULL) && written==DWORD(length);
        }
        if (ok) ok=!!FlushFileBuffers(file);
        if (!CloseHandle(file)) ok=false;
        if (ok) { count=0; started=true; }
        return ok && !dropped;
    }

    static bool calibrate() {
        const DWORD size=256*1024;
        MEMORYSTATUS mem={sizeof(mem)}; GlobalMemoryStatus(&mem);
        if(mem.dwAvailPhys<8*1024*1024) return false;
        take("cal_before","-");
        BYTE* ptr=(BYTE*)VirtualAlloc(NULL,size,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
        if (!ptr) return false;
        memset(ptr,0x33,size); take("cal_virtual","-");
        if(!VirtualFree(ptr,0,MEM_RELEASE)) return false;
        take("cal_virtual_free","-");
        ptr=(BYTE*)XPhysicalAlloc(size,MAXULONG_PTR,0,PAGE_READWRITE);
        if (!ptr) return false;
        memset(ptr,0x55,size); take("cal_physical","-");
        XPhysicalFree(ptr); take("cal_physical_free","-");
        return true;
    }
}
extern "C" void xr_pda_page_mark(const char* phase,const char* name) {
    pda_pages::take(phase,name);
}
extern "C" bool xr_pda_page_texture(const char* name) {
    return GetCurrentThreadId()==pda_pages::thread && pda_pages::detail && name &&
        (!_strnicmp(name,"ui\\",3) || !_strnicmp(name,"map\\",4));
}
