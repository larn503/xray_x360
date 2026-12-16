#pragma once

#include "alife_brain_trace.h"

namespace alife_brain_trace {
    enum Phase { ZoneChoice, TaskTarget, Movement, PathSearch, PhaseCount };

    struct PhaseCost {
        u64 ticks, peak;
        u32 calls, failures, peak_object;
    };

    struct Phases {
        PhaseCost cost[Count][PhaseCount];
    };

    class PhaseScope {
    public:
        explicit PhaseScope(Phase phase);
        ~PhaseScope();
        void failed(bool failed) { failed_ = failed; }

    private:
        PhaseCost* cost_;
        u64 start_;
        bool failed_;
        PhaseScope(const PhaseScope&);
        PhaseScope& operator=(const PhaseScope&);
    };
}

extern "C" void xr_alife_phase_trace_take(alife_brain_trace::Phases* out);
