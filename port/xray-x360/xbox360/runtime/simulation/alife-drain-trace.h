#pragma once

namespace alife_drain {
    enum { Capacity = 128 };
    struct Event {
        u32 frame, queued, age, remaining, respawner;
        u64 ticks;
    };
}

extern "C" void xr_alife_drain_reset();
extern "C" u32 xr_alife_drain_copy(alife_drain::Event* out, u32& dropped);
