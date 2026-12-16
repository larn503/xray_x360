#ifndef XR_CORDON_SCHEDULER_DWELL_H
#define XR_CORDON_SCHEDULER_DWELL_H

namespace scheduler_dwell {
struct Event {
    u64 ticks;
    u32 vtable, id, frame, updateDelta;
};

struct Window {
    u32 count, dropped;
    Event events[32];
};

void begin(u64 counterFrequency);
const Window& end();
}

#endif
