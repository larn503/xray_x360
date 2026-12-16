// Included inside pda_pages, after the title page statistics ABI declaration.
struct PcmEvent {
    DWORD frame, release, first_line, lines, payload, before_pages, after_pages;
};
static PcmEvent pcm_events[512];
static volatile LONG pcm_lock;
static DWORD pcm_count, pcm_dropped, pcm_written;
static void pcm_enter() {
    while (InterlockedCompareExchange(&pcm_lock,1,0)) Sleep(0);
}
extern "C" DWORD xr_pcm_virtual_pages() {
    Statistics stats={0};
    stats.size=sizeof(stats);
    return MmQueryStatistics(&stats)==0 ? stats.title.virtual_pages : MAXDWORD;
}
extern "C" void xr_pcm_record(DWORD release,DWORD first,DWORD lines,DWORD payload,DWORD before) {
    const DWORD after=xr_pcm_virtual_pages();
    pcm_enter();
    if (pcm_count<_countof(pcm_events)) {
        PcmEvent& e=pcm_events[pcm_count++];
        e.frame=Device.dwFrame; e.release=release; e.first_line=first; e.lines=lines;
        e.payload=payload; e.before_pages=before; e.after_pages=after;
    } else ++pcm_dropped;
    InterlockedExchange(&pcm_lock,0);
}
static DWORD pcm_checkpoint() {
    pcm_enter();
    const DWORD count=pcm_count;
    InterlockedExchange(&pcm_lock,0);
    return count;
}
static bool pcm_flush() {
    // Published events are immutable; no file I/O under the audio-side lock.
    const DWORD end=pcm_checkpoint();
    if (end==pcm_written) return pcm_dropped==0;
    HANDLE f=CreateFileA("game:\\session_pcm_groups.log",GENERIC_WRITE,FILE_SHARE_READ,NULL,
                         pcm_written ? OPEN_EXISTING : CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (f==INVALID_HANDLE_VALUE) return false;
    bool ok=SetFilePointer(f,0,NULL,FILE_END)!=INVALID_SET_FILE_POINTER;
    for (DWORD i=pcm_written;ok && i<end;++i) {
        const PcmEvent& e=pcm_events[i];
        char line[224];
        const int n=sprintf_s(line,sizeof(line),"PCM seq=%u frame=%u release=%u first=%u lines=%u payload=%u before=%u after=%u\r\n",
                              i+1,e.frame,e.release,e.first_line,e.lines,e.payload,e.before_pages,e.after_pages);
        DWORD written=0;
        ok=n>0 && WriteFile(f,line,n,&written,NULL) && written==DWORD(n);
    }
    if (ok) ok=!!FlushFileBuffers(f);
    if (!CloseHandle(f)) ok=false;
    if (ok) pcm_written=end;
    return ok && pcm_dropped==0;
}
