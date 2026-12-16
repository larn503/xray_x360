#ifndef XR_CORDON_PARTICLE_COST_H
#define XR_CORDON_PARTICLE_COST_H

namespace particle_cost {
enum Phase { Scheduled, Lifetime, Simulation, Spatial, Effect, Actions, Animate, Collision, Bounds, Count };

struct Cost {
    u32 calls;
    u64 items;
    u64 ticks;
    u64 maxTicks;
};

extern DWORD routeThread;
extern u32 simulationDepth;
extern Cost costs[Count];

inline u64 timer()
{
    LARGE_INTEGER value;
    QueryPerformanceCounter(&value);
    return value.QuadPart;
}

inline bool onRouteThread()
{
    return routeThread != 0 && routeThread == GetCurrentThreadId();
}

class Measure {
public:
    Measure(Phase phase, bool enabled, u32 items = 0)
        : phase_(phase), items_(items), start_(enabled ? timer() : 0) {}

    ~Measure()
    {
        if (!start_)
            return;
        const u64 elapsed = timer() - start_;
        Cost& cost = costs[phase_];
        ++cost.calls;
        cost.items += items_;
        cost.ticks += elapsed;
        if (elapsed > cost.maxTicks)
            cost.maxTicks = elapsed;
    }

private:
    Measure(const Measure&);
    Measure& operator=(const Measure&);
    Phase phase_;
    u32 items_;
    u64 start_;
};

class SimulationScope {
public:
    explicit SimulationScope(bool enabled) : enabled_(enabled), measure_(Simulation, enabled)
    {
        if (enabled_)
            ++simulationDepth;
    }

    ~SimulationScope()
    {
        if (enabled_)
            --simulationDepth;
    }

private:
    bool enabled_;
    Measure measure_;
};
}
#endif
