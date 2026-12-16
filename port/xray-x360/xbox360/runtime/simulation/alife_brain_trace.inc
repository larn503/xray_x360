#include "alife_brain_trace.h"

namespace alife_brain_trace {
namespace {
    volatile LONG owner;
    bool active;
    Frame frame;
    Kind phase_kind;
    u32 phase_object;
}

Scope::Scope(Kind kind, u32 object, u32 vertex)
    : start_(0), kind_(kind), object_(object), vertex_(vertex)
{
    const DWORD scheduledThread = DWORD(InterlockedCompareExchange(&owner, 0, 0));
    if (scheduledThread != GetCurrentThreadId() || active)
        return;

    phase_kind = kind;
    phase_object = object;
    active = true;
    start_ = alife_work::tick();
}

Scope::~Scope()
{
    if (!start_)
        return;

    const u64 elapsed = alife_work::tick() - start_;
    Sample& row = frame.rows[kind_];
    ++row.calls;
    row.ticks += elapsed;
    if (elapsed > row.longest) {
        row.longest = elapsed;
        row.object = object_;
        row.vertex = vertex_;
    }
    active = false;
}
}

extern "C" void xr_alife_brain_trace_take(alife_brain_trace::Frame* out)
{
    *out = alife_brain_trace::frame;
    ZeroMemory(&alife_brain_trace::frame, sizeof(alife_brain_trace::frame));
}
#include "alife-brain-phases.inc"
