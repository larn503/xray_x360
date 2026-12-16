#pragma once

namespace sector_trace {
    struct Ray {
        u64 ticks;
        u32 calls;
    };

    struct Sample {
        Ray portal, world;
        u64 ticks, worst, worst_portal, worst_world;
        u32 calls, hits, invalid, worst_hit, point[3];
    };
}

extern "C" void xr_sector_trace_configure(bool enabled);
extern "C" void xr_sector_trace_take(sector_trace::Sample* out);
