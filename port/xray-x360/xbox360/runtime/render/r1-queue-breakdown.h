#pragma once

namespace r1_queue_breakdown {
    enum { Bind, Submit, Clear, Calls, Fields };
    struct Peak {
        u64 ticks[3];
        u32 frame, object_id, visual_type;
        char name[96];
    };

    extern "C" void xr_r1_queue_measure(bool enabled);
    extern "C" void xr_r1_queue_snapshot(u64 (&out)[Fields]);
    extern "C" void xr_r1_queue_peak(Peak* out);
}
