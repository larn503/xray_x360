#include "spawn_phases.h"

namespace {
    spawn_phases::Frame spawn_phase_frame;
}

extern "C" void xr_spawn_phase_end(spawn_phases::Phase phase,u64 start)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    asset_spawn_detail::PhaseCost& cost=spawn_phase_frame.phase[phase];
    cost.ticks+=u64(now.QuadPart)-start;
    ++cost.calls;
}

extern "C" void xr_spawn_phase_take(spawn_phases::Frame* out)
{
    *out=spawn_phase_frame;
    ZeroMemory(&spawn_phase_frame,sizeof(spawn_phase_frame));
}
