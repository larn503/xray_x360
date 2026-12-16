#include "respawn_spawn_trace.h"

namespace respawn_spawn_trace {
namespace {
    volatile LONG main_thread;
    volatile LONG respawn_thread;
    bool active[Count];
    Frame frame;

    bool on_thread(volatile LONG& owner)
    {
        const DWORD thread = DWORD(InterlockedCompareExchange(&owner, 0, 0));
        return thread == GetCurrentThreadId();
    }
}

bool profiling_respawn()
{
    return on_thread(respawn_thread);
}

Scope::Scope(Phase phase) : phase_(phase), start_(0)
{
    if (phase == Respawn) {
        if (InterlockedCompareExchange(&respawn_thread, LONG(GetCurrentThreadId()), 0) != 0)
            return;
    } else if (!on_thread(phase == ClientSpawn ? main_thread : respawn_thread) || active[phase]) {
        return;
    }
    active[phase] = true;
    start_ = alife_work::tick();
}

Scope::~Scope()
{
    if (!start_)
        return;

    Cost& cost = frame.phase[phase_];
    cost.ticks += alife_work::tick() - start_;
    ++cost.calls;
    active[phase_] = false;
    if (phase_ == Respawn)
        InterlockedExchange(&respawn_thread, 0);
}
}

extern "C" void xr_respawn_spawn_trace_enable(bool enabled)
{
    InterlockedExchange(&respawn_spawn_trace::main_thread, enabled ? LONG(GetCurrentThreadId()) : 0);
}

extern "C" void xr_respawn_spawn_trace_take(respawn_spawn_trace::Frame* out)
{
    *out = respawn_spawn_trace::frame;
    ZeroMemory(&respawn_spawn_trace::frame, sizeof(respawn_spawn_trace::frame));
}
