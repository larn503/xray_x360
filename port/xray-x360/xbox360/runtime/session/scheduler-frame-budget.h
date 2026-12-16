#pragma once

namespace scheduler_frame {
    struct Window {
        u64 realtime_max_ticks;
        u32 realtime_frame, realtime_vtable, realtime_calls;
        u32 deadline_checks, budget_stops, deferred_frames, max_due_ms, max_update_late_ms;
    };

    extern bool check_each, measuring;
    extern Window window;

    void begin();
    const Window& end();
    void record_realtime(u32 vtable, u64 ticks);
}
