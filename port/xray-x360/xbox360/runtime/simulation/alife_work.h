#pragma once

namespace alife_work {
    struct Frame {
        u64 switching, scheduled;
        u32 sweeps, visited, online, offline, level_size, scheduled_size, scheduled_limit;
    };
}

extern "C" void xr_alife_switch_budget(bool seconds);
extern "C" void xr_alife_measure_enable(bool enabled);
extern "C" void xr_alife_measure_take(alife_work::Frame* out);
extern "C" void xr_alife_measure_transition(bool online);
extern "C" u64 xr_alife_switch_budget_us();
