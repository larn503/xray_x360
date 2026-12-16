#pragma once

namespace smart_zone_phases {
struct Event {
    u64 elapsed, before, callback, after;
    u32 id, frame, interval, entered;
    char name[64];
};

struct Window {
    u32 calls, callbacks, invalid, count, dropped;
    Event peak;
    Event slow[16];
};
}

extern "C" void xr_smart_zone_phases_begin(u64 threshold);
extern "C" const smart_zone_phases::Window* xr_smart_zone_phases_end();
