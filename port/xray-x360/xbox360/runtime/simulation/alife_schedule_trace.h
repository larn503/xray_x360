#pragma once

namespace alife_schedule_trace {
    struct Sample {
        u64 elapsed;
        u32 id;
        char section[64];
        char name[64];
    };

    struct Frame {
        u64 ticks;
        u32 calls;
        Sample longest;
    };
}

extern "C" void xr_alife_schedule_trace_take(alife_schedule_trace::Frame* out);
