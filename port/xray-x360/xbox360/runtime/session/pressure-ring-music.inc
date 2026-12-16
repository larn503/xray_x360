// Read system page counts across each music target lifetime transition. No disk I/O here.
struct PressureMusicSample { DWORD key, free, heap, virt, phys; };
static bool music_pages(PressureMusicSample& s) {
    pda_pages::Statistics mm={0}; mm.size=sizeof(mm);
    if(pda_pages::MmQueryStatistics(&mm)) return false;
    s.free=mm.title.available; s.heap=mm.title.heap;
    s.virt=mm.title.virtual_pages; s.phys=mm.title.physical;
    return true;
}
extern "C" bool xr_pressure_music_begin(LPCSTR name,PressureMusicSample& s) {
    if(!name || (!strstr(name,"\\music\\") && !strstr(name,"/music/"))) return false;
    DWORD hash=2166136261u;
    for(const char* c=name;*c;++c) hash=(hash^static_cast<BYTE>(*c))*16777619u;
    s.key=hash;
    return music_pages(s);
}
extern "C" void xr_pressure_music_end(const PressureMusicSample& a,const void* target,DWORD closing) {
    PressureMusicSample b;
    if(!music_pages(b)) return;
    using namespace frame_pressure;
    sdk_memory::enter();
    const DWORD seq=++ring.music_count;
    Music& m=ring.music[(seq-1)%_countof(ring.music)];
    m.seq=seq; m.frame=current_frame; m.key=a.key; m.target=reinterpret_cast<DWORD>(target); m.closing=closing;
    m.before=a.free; m.after=b.free; m.heap=LONG(b.heap)-LONG(a.heap);
    m.virt=LONG(b.virt)-LONG(a.virt); m.phys=LONG(b.phys)-LONG(a.phys);
    sdk_memory::leave();
}
