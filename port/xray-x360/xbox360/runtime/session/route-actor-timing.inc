#include "route-update-timing.h"

namespace route_update_timing {
namespace {
    Samples<ActorEvent> actors;

    class ActorScope {
        ActorEvent event;
        u64 start,last;
        ActorPhase phase;
    public:
        ActorScope(u32 frame,u32 object,u32 elapsed)
            : start(xr_cordon_update_timing?clock():0)
        {
            if (!start) return;
            ZeroMemory(&event,sizeof(event));
            event.frame=frame;
            event.object=object;
            event.elapsed_ms=elapsed;
            last=start;
            phase=Setup;
        }

        void next(ActorPhase phase_after)
        {
            if (!start) return;
            const u64 now=clock();
            event.phase[phase]+=now-last;
            last=now;
            phase=phase_after;
        }

        ~ActorScope()
        {
            if (!start) return;
            next(Tail);
            event.ticks=last-start;
            actors.add(event);
        }
    };
}

extern "C" const Samples<ActorEvent>* xr_cordon_actor_update_samples() { return &actors; }
}
