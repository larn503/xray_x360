// Sequential main-thread stages of CRender::Calculate and CRender::Render.
namespace render_pass_clock {
enum Pass { Hom,Sector,Portals,StaticVisibility,DynamicVisibility,ShadowCalc,
    TargetBegin,Hud,Opaque,Details,Sky,Lighting,Secondary,Sorted,Glows,Flares,Weather,TargetEnd,Count };
static u64 totals[Count],previous;
static unsigned active=Count;
static void enter(unsigned next) {
    LARGE_INTEGER stamp;
    QueryPerformanceCounter(&stamp);
    if(active<Count)totals[active]+=stamp.QuadPart-previous;
    previous=stamp.QuadPart;
    active=next;
}
extern "C" void xr_r1_pass_totals(u64* out) {
    CopyMemory(out,totals,sizeof(totals));
}
}
