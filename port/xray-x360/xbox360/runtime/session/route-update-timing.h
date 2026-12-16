#pragma once

extern "C" bool xr_cordon_update_timing;

namespace route_update_timing {
enum ActorPhase { Setup, Inventory, Tasks, Movement, Contacts, Base, Tail, ActorPhases };
enum { Kept = 12 };

IC u64 clock()
{
    LARGE_INTEGER tick;
    QueryPerformanceCounter(&tick);
    return tick.QuadPart;
}

template <typename Event>
struct Samples {
    u32 count;
    Event longest[Kept];

    void add(const Event& event)
    {
        ++count;
        if (event.ticks<=longest[Kept-1].ticks) return;
        u32 slot=Kept-1;
        while (slot && event.ticks>longest[slot-1].ticks) {
            longest[slot]=longest[slot-1];
            --slot;
        }
        longest[slot]=event;
    }
};

struct ActorEvent {
    u64 ticks, phase[ActorPhases];
    u32 frame, object, elapsed_ms;
};

struct SwitchEvent {
    u64 ticks, setup, visit_ticks, longest_visit;
    u32 frame, visits, object;
};

extern "C" const Samples<ActorEvent>* xr_cordon_actor_update_samples();
extern "C" const Samples<SwitchEvent>* xr_cordon_alife_switch_samples();
}
