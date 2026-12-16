// Main thread only. The caller's timestamp is inside FrameMove. Account for
// the active phase at that exact time as well as previously completed phases.
namespace xr_frame_phase {
enum Kind { Outside,Update,Dispatch,Begin,Render,End,Present,Join,Fallback,Count };
static unsigned current;
static u64 since,totals[Count];
static void enter(unsigned next) {
    LARGE_INTEGER now;QueryPerformanceCounter(&now);
    if(since)totals[current]+=now.QuadPart-since;
    since=now.QuadPart;current=next;
}
extern "C" void xr_sample_frame_phases(u64 at,u64* out) {
    CopyMemory(out,totals,sizeof(totals));
    if(since && at>=since)out[current]+=at-since;
}
}
