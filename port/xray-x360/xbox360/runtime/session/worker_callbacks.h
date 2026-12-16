#pragma once

namespace worker_callbacks {
    struct Sample {
        u64 total, waiting;
        u32 index, method, measured, dropped;
    };
}

extern "C" void xr_worker_callbacks_enable(bool enabled);
extern "C" void xr_worker_callbacks_take(worker_callbacks::Sample* sample);
