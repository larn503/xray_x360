// Snapshot and file I/O run on the game thread, outside allocation callbacks.
namespace frame_pressure {
    static bool flush(DWORD reason) {
        sdk_memory::enter();
        ring.magic=0x46505231; ring.version=2; ring.bytes=sizeof(Image);
        ring.reason=reason; ring.frame=current_frame;
        memcpy(&copy,&ring,sizeof(copy));
        sdk_memory::leave();
        HANDLE f=CreateFileA("game:\\session_frame_pressure.bin",GENERIC_WRITE,FILE_SHARE_READ,NULL,
            started?OPEN_EXISTING:CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        if (f==INVALID_HANDLE_VALUE) { io_failed=true; return false; }
        DWORD wrote=0;
        bool ok=SetFilePointer(f,0,NULL,FILE_END)!=INVALID_SET_FILE_POINTER &&
            WriteFile(f,&copy,sizeof(copy),&wrote,NULL) && wrote==sizeof(copy) && FlushFileBuffers(f);
        if(!CloseHandle(f)) ok=false;
        if(!ok) io_failed=true;
        else { started=true; ++collected; }
        return ok;
    }
    static void step(u32 frame) {
        if(enabled && frame==current_frame) return;
        pda_pages::Statistics mm={0}; mm.size=sizeof(mm);
        if(pda_pages::MmQueryStatistics(&mm)!=0) { io_failed=true; return; }
        const DWORD pcm=pda_pages::pcm_checkpoint();
        const pda_pages::Section& t=mm.title;
        sdk_memory::enter();
        current_frame=frame; enabled=true;
        const DWORD seq=++ring.frame_count;
        const DWORD last=seq>1 ? ring.frames[(seq-2)%Frames].free : t.available;
        Frame& f=ring.frames[(seq-1)%Frames];
        f.seq=seq; f.frame=frame; f.free=t.available; f.physical=t.physical;
        f.heap=t.heap; f.virt=t.virtual_pages; f.pool=t.pool;
        f.rest=t.stack+t.image+t.tables+t.cache;
        f.sdk=sdk_memory::state.physical_excess;
        for(unsigned i=0;i<sdk_memory::Families;++i) f.sdk+=sdk_memory::state.owners[i][1].bytes;
        f.pcm=pcm; f.event_seq=ring.event_count;
        sdk_memory::leave();
        // Save every new quarter-MiB band below 2 MiB once, including a large single drop.
        // Keep this separate from timed route telemetry and never retry writes every frame.
        static DWORD lowest_band=8;
        const DWORD band=t.available/64u;
        if (band<lowest_band) {
            lowest_band=band;
            if(!flush(0x200u+band) || !xr_cordon_core_sites(0x200u+band,frame)) io_failed=true;
        }
        DWORD bands=0;
        for(unsigned i=0;i<5;++i) if(t.available<=(4096u>>i)) bands|=1u<<i;
        const bool dropped=!large_drop && t.available<=1024 && last>t.available && last-t.available>=128;
        if(dropped) large_drop=true;
        if((bands & ~band_mask) || dropped) {
            band_mask|=bands;
            flush(0x100u|bands|(dropped?0x80u:0));
        }
    }
    static bool finish() {return flush(2) && !io_failed;}
}
extern "C" void xr_pressure_create_begin() {
    sdk_memory::enter();
    if(frame_pressure::enabled) {
        frame_pressure::alloc_thread=GetCurrentThreadId();
        frame_pressure::call_allocs=frame_pressure::call_bytes=frame_pressure::call_failed_bytes=0;
    }
    sdk_memory::leave();
}
extern "C" void xr_pressure_create_end(HRESULT hr) {
    using namespace frame_pressure;
    sdk_memory::enter();
    const bool active=alloc_thread!=0;
    if(active) {
        ++ring.state_calls;
        if(FAILED(hr)) ++ring.state_failed;
        ring.last_hr=hr;
        ring.state_last_calls=call_allocs; ring.state_last_bytes=call_bytes;
        ring.state_last_failed_bytes=call_failed_bytes;
        alloc_thread=0;
    }
    sdk_memory::leave();
    if(active && FAILED(hr)) flush(3);
}
