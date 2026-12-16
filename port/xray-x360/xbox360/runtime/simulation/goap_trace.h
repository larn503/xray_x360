#pragma once
#include "../spatial/particle_cost.h"

namespace npc_state_goap {
enum Phase { Check, Search, Transition, Execute, Outside, Count };
enum { CollectorKinds=7, ActionKinds=2 };
enum ActionStage { Leaving, Entering };

struct Timing {
    u64 ticks, max;
    u32 calls;

    void add(u64 elapsed)
    {
        ticks+=elapsed;
        ++calls;
        if (elapsed>max) max=elapsed;
    }
};

struct Update {
    u64 elapsed;
    Timing phases[Count], evaluator[Count], collector[CollectorKinds];
    Timing action[ActionKinds];
    u32 actionId[ActionKinds],cached,failed,visited;
};

extern bool marked_script_call();
extern unsigned depth, evaluating, calls;
extern Phase current;
extern Update sample, total, longest;

inline bool root()
{
    return particle_cost::onRouteThread() && depth==1;
}

class UpdateScope {
public:
    UpdateScope():active_(particle_cost::onRouteThread() && (depth || marked_script_call())), start_(0)
    {
        if (active_ && ++depth==1) {
            ZeroMemory(&sample,sizeof(sample));
            current=Outside;
            sample.actionId[Leaving]=sample.actionId[Entering]=u32(-1);
            start_=particle_cost::timer();
        }
    }

    ~UpdateScope()
    {
        if (!active_) return;
        --depth;
        if (!start_) return;
        sample.elapsed=particle_cost::timer()-start_;
        ++calls;
        total.elapsed+=sample.elapsed;
        total.cached+=sample.cached;
        total.failed+=sample.failed;
        total.visited+=sample.visited;
        for (unsigned i=0;i<Count;++i) {
            accumulate(total.phases[i],sample.phases[i]);
            accumulate(total.evaluator[i],sample.evaluator[i]);
        }
        for (unsigned i=0;i<CollectorKinds;++i) accumulate(total.collector[i],sample.collector[i]);
        for (unsigned i=0;i<ActionKinds;++i) accumulate(total.action[i],sample.action[i]);
        if (sample.elapsed>longest.elapsed) longest=sample;
    }

private:
    static void accumulate(Timing& sum,const Timing& part)
    {
        sum.ticks+=part.ticks;
        sum.calls+=part.calls;
        if (part.max>sum.max) sum.max=part.max;
    }

    const bool active_;
    u64 start_;
};

class Region {
public:
    explicit Region(Phase phase):phase_(phase), previous_(Outside), start_(root() ? particle_cost::timer() : 0)
    {
        if (start_) {
            previous_=current;
            current=phase_;
        }
    }

    ~Region()
    {
        if (!start_) return;
        sample.phases[phase_].add(particle_cost::timer()-start_);
        current=previous_;
    }

private:
    const Phase phase_;
    Phase previous_;
    const u64 start_;
};

class ActionScope {
public:
    ActionScope(ActionStage stage,u32 id):stage_(stage),start_(root() ? particle_cost::timer() : 0)
    {
        if (start_) sample.actionId[stage_]=id;
    }
    ~ActionScope()
    {
        if (start_) sample.action[stage_].add(particle_cost::timer()-start_);
    }
private:
    const ActionStage stage_;
    const u64 start_;
};

class EvaluatorScope {
public:
    EvaluatorScope():active_(particle_cost::onRouteThread() && depth), start_(0), phase_(Outside)
    {
        if (active_ && ++evaluating==1) {
            phase_=current;
            start_=particle_cost::timer();
        }
    }

    ~EvaluatorScope()
    {
        if (!active_) return;
        --evaluating;
        if (start_) sample.evaluator[phase_].add(particle_cost::timer()-start_);
    }

private:
    const bool active_;
    u64 start_;
    Phase phase_;
};
}
