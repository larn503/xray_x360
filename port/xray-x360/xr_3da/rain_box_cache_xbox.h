#pragma once

// Cached node addresses belong to the game spatial tree. They are read only
// under its query lock and invalidated when its topology changes.
volatile LONG& rain_box_tree_changed();

inline void invalidate_rain_box_tree()
{
    InterlockedExchange(&rain_box_tree_changed(),1);
}

#ifdef XR_RAIN_BOX_BENCHMARK
struct RainBoxStats
{
    u32 queries, reused, stored, invalidations, overflow, audited, mismatches;
};
void xr_rain_box_test_mode(bool enabled,bool audit);
RainBoxStats xr_rain_box_test_stats();
#endif
