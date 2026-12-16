#pragma once

namespace cell_visual_lookup {
    enum Mode { Off, Control, Use, Verify };
    struct Stats {
        u64 calls, dense, missing, probes, compared, mismatches, ticks;
        u32 capacity, entries;
    };
}

extern "C" void xr_cell_visual_lookup_mode(unsigned mode);
extern "C" void xr_cell_visual_lookup_timing(bool enabled);
extern "C" void xr_cell_visual_lookup_snapshot(cell_visual_lookup::Stats& out);
