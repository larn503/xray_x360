#pragma once

namespace r1_bind_spike {
    struct Sample {
        u64 peak_ticks;
        u32 frame, stage, calls, frames, fence_total, prior_pending;
        u32 peak_fence_waiting_at_start, peak_fence_pending_at_return;
        u32 threshold_count;
        char texture[80];
    };
}

extern "C" void xr_bind_spike_config(bool sample_fences);
extern "C" void xr_bind_spike_reset();
extern "C" void xr_bind_spike_read(r1_bind_spike::Sample* out);
