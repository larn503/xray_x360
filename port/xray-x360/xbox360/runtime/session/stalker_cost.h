#ifndef XR_CORDON_STALKER_COST_H
#define XR_CORDON_STALKER_COST_H
#include "../spatial/particle_cost.h"

namespace stalker_cost {
enum Phase { Scheduled, ObjectHandler, Animation, Agent, Vision, VisionDispatch, Enemies, Memory, Inherited, Scripts, Think, Touch, Inventory, Physics, Brain, Movement, Count };
extern particle_cost::Cost costs[Count];

class Measure {
public:
    Measure(Phase phase, bool enabled)
        : phase_(phase), start_(enabled ? particle_cost::timer() : 0) {}

    ~Measure()
    {
        if (!start_)
            return;
        const u64 elapsed = particle_cost::timer() - start_;
        particle_cost::Cost& cost = costs[phase_];
        ++cost.calls;
        cost.ticks += elapsed;
        if (elapsed > cost.maxTicks)
            cost.maxTicks = elapsed;
    }

private:
    Measure(const Measure&);
    Measure& operator=(const Measure&);
    Phase phase_;
    u64 start_;
};
}
#endif
