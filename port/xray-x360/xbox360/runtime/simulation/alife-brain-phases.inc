#include "alife-brain-phases.h"

namespace alife_brain_trace {
namespace {
    Phases phases;
}

PhaseScope::PhaseScope(Phase phase) : cost_(0), start_(0), failed_(false)
{
    const DWORD scheduled_thread = DWORD(InterlockedCompareExchange(&owner,0,0));
    if (scheduled_thread != GetCurrentThreadId() || !active)
        return;
    cost_ = &phases.cost[phase_kind][phase];
    start_ = alife_work::tick();
}

PhaseScope::~PhaseScope()
{
    if (!cost_)
        return;
    const u64 elapsed = alife_work::tick()-start_;
    ++cost_->calls;
    cost_->failures += failed_;
    cost_->ticks += elapsed;
    if (elapsed > cost_->peak) {
        cost_->peak = elapsed;
        cost_->peak_object = phase_object;
    }
}
}

extern "C" void xr_alife_phase_trace_take(alife_brain_trace::Phases* out)
{
    *out = alife_brain_trace::phases;
    ZeroMemory(&alife_brain_trace::phases,sizeof(alife_brain_trace::phases));
}
