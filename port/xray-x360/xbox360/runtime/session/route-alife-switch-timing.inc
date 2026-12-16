#include "route-update-timing.h"

namespace route_update_timing {
namespace {
    Samples<SwitchEvent> switches;

    class SwitchScope {
        SwitchEvent event;
        u64 start;
    public:
        explicit SwitchScope(u32 frame) : start(xr_cordon_update_timing?clock():0)
        {
            if (!start) return;
            ZeroMemory(&event,sizeof(event));
            event.frame=frame;
            event.object=u32(-1);
        }

        void after_setup() { if (start) event.setup=clock()-start; }
        u64 begin_visit() const { return start?clock():0; }

        void finish_visit(u64 visit,u32 object)
        {
            const u64 elapsed=clock()-visit;
            ++event.visits;
            event.visit_ticks+=elapsed;
            if (elapsed>event.longest_visit) {
                event.longest_visit=elapsed;
                event.object=object;
            }
        }

        ~SwitchScope()
        {
            if (!start) return;
            event.ticks=clock()-start;
            switches.add(event);
        }
    };
}

extern "C" const Samples<SwitchEvent>* xr_cordon_alife_switch_samples() { return &switches; }
}
