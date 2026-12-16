// Title-wide diagnostic for XDK allocations. Never allocate or log inside an allocator callback.
#ifdef _XBOX
extern "C" void* _ReturnAddress(void);
#pragma intrinsic(_ReturnAddress)
#endif
namespace sdk_memory {
    enum { Capacity=32768, BucketCount=16384, Families=5, SiteLimit=256 };
    struct Allocation { void* pointer; DWORD size, excess; unsigned site, next; };
    struct Total { unsigned bytes, blocks; };
    struct Site { DWORD caller, kind; Total live; };
    static Site sites[SiteLimit+1];
    struct Snapshot {
        Total owners[Families][2];
        unsigned physical_excess, physical_unknown;
        unsigned peak_blocks, overflow, unmatched, failed, site_overflow;
    };
    static Allocation pool[Capacity+1];
    static unsigned heads[BucketCount], recycled, fresh, live_blocks;
    static Snapshot state;
    static volatile LONG lock;

    static void enter() { while (InterlockedCompareExchange(&lock,1,0)) Sleep(0); }
    static void leave() { InterlockedExchange(&lock,0); }
    static unsigned bucket(void* p) {
        const unsigned n=reinterpret_cast<unsigned>(p);
        return ((n>>4)^(n>>15)^(n>>24)) & (BucketCount-1);
    }
    static unsigned family(DWORD attr) {
        const unsigned id=(attr>>16)&255;
        if (id==eXALLOCAllocatorId_D3D || id==eXALLOCAllocatorId_D3DAlloc) return 0;
        if (id==eXALLOCAllocatorId_D3DX || id==eXALLOCAllocatorId_XGRAPHICS) return 1;
        if (id==eXALLOCAllocatorId_XAUDIO || id==eXALLOCAllocatorId_XAUDIO2 || id==eXALLOCAllocatorId_XACT) return 2;
        return id<=eXALLOCAllocatorId_GameMax ? 3 : 4;
    }
    static unsigned site_for(DWORD caller,DWORD attr) {
        const DWORD kind=attr & 0x80ff1fff; // memory type, allocator ID and object type
        unsigned pos=((caller>>3)^kind^(kind>>16)) & (SiteLimit-1);
        for (unsigned i=0;i<SiteLimit;++i) {
            Site& s=sites[pos];
            if (!s.caller) { s.caller=caller; s.kind=kind; return pos; }
            if (s.caller==caller && s.kind==kind) return pos;
            pos=(pos+1)&(SiteLimit-1);
        }
        ++state.site_overflow;
        return SiteLimit;
    }
    static void add(void* p,DWORD size,DWORD attr,DWORD caller=1, DWORD excess=0) {
        enter();
        frame_pressure::event(p?0:1,caller,attr,size,excess);
        if (!p) ++state.failed;
        else if (!recycled && fresh==Capacity) ++state.overflow;
        else {
            unsigned index;
            if (recycled) { index=recycled; recycled=pool[index].next; }
            else index=++fresh;
            Allocation& a=pool[index];
            const unsigned h=bucket(p);
            const unsigned site=site_for(caller,attr);
            a.pointer=p; a.size=size; a.excess=excess;
            if (excess==0xffffffffu) ++state.physical_unknown;
            else state.physical_excess+=excess; a.site=site | (family(attr)<<16) | (attr & 0x80000000);
            a.next=heads[h]; heads[h]=index;
            sites[site].live.bytes+=size; ++sites[site].live.blocks;
            Total& t=state.owners[family(attr)][attr>>31];
            t.bytes+=size; ++t.blocks;
            if (++live_blocks>state.peak_blocks) state.peak_blocks=live_blocks;
        }
        leave();
    }
    static void remove(void* p) {
        if (!p) return;
        enter();
        unsigned* link=&heads[bucket(p)];
        while (*link && pool[*link].pointer!=p) link=&pool[*link].next;
        if (!*link) ++state.unmatched;
        else {
            const unsigned index=*link;
            Allocation& a=pool[index];
            Site& site=sites[a.site & 0xffff];
            frame_pressure::event(2,site.caller,site.kind,a.size,a.excess);
            if (a.excess==0xffffffffu) --state.physical_unknown;
            else state.physical_excess-=a.excess;
            site.live.bytes-=a.size; --site.live.blocks;
            Total& t=state.owners[(a.site>>16)&255][a.site>>31];
            t.bytes-=a.size; --t.blocks;
            --live_blocks;
            *link=a.next; a.next=recycled; recycled=index;
        }
        leave();
    }
    static void snapshot(Snapshot& out) { enter(); out=state; leave(); }
    static void format(char (&row)[560]) {
        Snapshot s;
        snapshot(s);
        const char* names[]={"d3d","d3dx","audio","game","other"};
        int used=sprintf_s(row,sizeof(row),"sdk_peak=%u sdk_overflow=%u sdk_unmatched=%u sdk_fail=%u sdk_site_overflow=%u sdk_p_excess=%u sdk_p_unknown=%u",
            s.peak_blocks,s.overflow,s.unmatched,s.failed,s.site_overflow,s.physical_excess,s.physical_unknown);
        for (unsigned i=0;i<Families;++i) {
            const Total* t=s.owners[i];
            used+=sprintf_s(row+used,sizeof(row)-used," %s_v=%u %s_p=%u %s_n=%u",
                names[i],t[0].bytes,names[i],t[1].bytes,names[i],t[0].blocks+t[1].blocks);
        }
    }
#ifdef _XBOX
    // At most a few KiB per memory checkpoint. Take the snapshot before opening the file.
    static void write_sites(unsigned frame,const char* point) {
        static bool started;
        Site copy[SiteLimit+1];
        enter(); memcpy(copy,sites,sizeof(copy)); leave();
        HANDLE f=CreateFileA("game:\\session_native_allocations.log",GENERIC_WRITE,FILE_SHARE_READ,NULL,
            started ? OPEN_EXISTING : CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        if (f==INVALID_HANDLE_VALUE) return;
        bool ok=SetFilePointer(f,0,NULL,FILE_END)!=INVALID_SET_FILE_POINTER;
        char buffer[2048];
        int n=sprintf_s(buffer,sizeof(buffer),"BEGIN frame=%u point=%s\r\n",frame,point);
        DWORD written=0;
        for (unsigned i=0;ok && i<=SiteLimit;++i) {
            const Site& s=copy[i];
            if (!s.live.blocks) continue;
            if (n>int(sizeof(buffer))-100) {
                ok=WriteFile(f,buffer,n,&written,NULL) && written==DWORD(n);
                n=0;
            }
            n+=sprintf_s(buffer+n,sizeof(buffer)-n,"SITE pc=%08x kind=%08x bytes=%u blocks=%u\r\n",
                s.caller,s.kind,s.live.bytes,s.live.blocks);
        }
        n+=sprintf_s(buffer+n,sizeof(buffer)-n,"END frame=%u\r\n",frame);
        if (ok) ok=WriteFile(f,buffer,n,&written,NULL) && written==DWORD(n) && FlushFileBuffers(f);
        CloseHandle(f);
        if (ok) started=true;
    }
#endif
}

extern "C" LPVOID WINAPI XMemAlloc(SIZE_T bytes,DWORD attr)
{
    void* p=XMemAllocDefault(bytes,attr);
    DWORD excess=0;
    if (p && (attr & 0x80000000u)) {
        const SIZE_T actual=XMemSizeDefault(p,attr);
        excess=actual==SIZE_T(-1) || actual<bytes ? 0xffffffffu : DWORD(actual-bytes);
    }
    sdk_memory::add(p,bytes,attr,reinterpret_cast<DWORD>(_ReturnAddress()),excess);
    return p;
}
extern "C" void WINAPI XMemFree(void* p,DWORD attr)
{
    sdk_memory::remove(p);
    XMemFreeDefault(p,attr);
}
extern "C" SIZE_T WINAPI XMemSize(void* p,DWORD attr)
{
    return XMemSizeDefault(p,attr);
}
