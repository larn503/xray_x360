#pragma once

#include "../spatial/particle_cost.h"

namespace planner_cost {
enum Phase { Update, Check, Search, Transition, Execute, Count };
enum Level { Root, Nested, LevelCount };

struct PlanCounts {
    u32 cached;
    u32 invalidated;
    u32 failed;
    u64 visited;
};

extern u32 brainDepth;
extern u32 updateDepth;
extern PlanCounts plans[LevelCount];
extern particle_cost::Cost costs[LevelCount][Count];

class BrainScope {
public:
    explicit BrainScope(bool active) : active_(active)
    {
        if (active_)
            ++brainDepth;
    }

    ~BrainScope()
    {
        if (active_)
            --brainDepth;
    }

private:
    bool active_;
};

class Measure {
public:
    Measure(Level level, Phase phase, bool active)
        : level_(level), phase_(phase), start_(active ? particle_cost::timer() : 0) {}

    ~Measure()
    {
        if (!start_)
            return;

        const u64 elapsed = particle_cost::timer() - start_;
        particle_cost::Cost& cost = costs[level_][phase_];
        ++cost.calls;
        cost.ticks += elapsed;
        if (elapsed > cost.maxTicks)
            cost.maxTicks = elapsed;
    }

private:
    Measure(const Measure&);
    Measure& operator=(const Measure&);
    Level level_;
    Phase phase_;
    u64 start_;
};

inline bool timing()
{
    return particle_cost::onRouteThread() && brainDepth;
}

inline Level currentLevel()
{
    return updateDepth > 1 ? Nested : Root;
}

class UpdateScope {
public:
    UpdateScope()
        : active_(timing()), level_(active_ && updateDepth ? Nested : Root), cost_(level_, Update, active_)
    {
        if (active_)
            ++updateDepth;
    }

    ~UpdateScope()
    {
        if (active_)
            --updateDepth;
    }

    bool active() const { return active_; }
    Level level() const { return level_; }

private:
    bool active_;
    Level level_;
    Measure cost_;
};
}
