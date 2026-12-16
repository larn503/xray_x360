#pragma once
#include "../spatial/particle_cost.h"

namespace npc_base_cost {
enum Phase {
    Base, Entity, Object, Binder, ConditionTime, ConditionUpdate, Fire, Blood, Wounds, Count
};

extern bool enabled;
extern u32 depth;
extern particle_cost::Cost costs[Count];

class Scope {
public:
    explicit Scope(bool timing):active_(timing && enabled) { if (active_) ++depth; }
    ~Scope() { if (active_) --depth; }
private:
    Scope(const Scope&);
    Scope& operator=(const Scope&);
    const bool active_;
};

class Measure {
public:
    explicit Measure(Phase phase):phase_(phase),
        start_(enabled && particle_cost::onRouteThread() && depth==1 ? particle_cost::timer() : 0) {}
    ~Measure()
    {
        if (!start_) return;
        const u64 elapsed=particle_cost::timer()-start_;
        particle_cost::Cost& target=costs[phase_];
        ++target.calls;
        target.ticks+=elapsed;
        if (target.maxTicks<elapsed) target.maxTicks=elapsed;
    }
private:
    Measure(const Measure&);
    Measure& operator=(const Measure&);
    const Phase phase_;
    const u64 start_;
};
}
