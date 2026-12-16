#pragma once
#include "rain_box_cache_xbox.h"

namespace {
#ifdef XR_RAIN_BOX_BENCHMARK
bool rain_box_enabled=true;
bool rain_box_audit=false;
RainBoxStats rain_box_stats;
#endif

void walk_rain_box(walker<true>& query)
{
#ifdef XR_RAIN_BOX_BENCHMARK
    ++rain_box_stats.queries;
    if (!rain_box_enabled) {
        query.walk(query.space->m_root,query.space->m_center,query.space->m_bounds);
        return;
    }
#endif
    enum { sets=16, ways=4 };
    struct PlanSet {
        SpatialBoxPlan plans[ways];
        bool valid[ways];
        unsigned next;
    };
    static PlanSet cache[sets];
    volatile LONG& dirty=rain_box_tree_changed();
    if (dirty && InterlockedExchange(&dirty,0)) {
        for (unsigned i=0;i<sets;++i) {
            ZeroMemory(cache[i].valid,sizeof(cache[i].valid));
            cache[i].next=0;
        }
#ifdef XR_RAIN_BOX_BENCHMARK
        ++rain_box_stats.invalidations;
#endif
    }

    // The grid selects a small set. Exact bounds, rather than proximity,
    // determine whether a query can reuse a previous traversal.
    const u32 x=u32(iFloor(query.center.x*.25f));
    const u32 z=u32(iFloor(query.center.z*.25f));
    PlanSet& set=cache[(x*73856093u ^ z*19349663u)&(sets-1)];
    for (unsigned i=0;i<ways;++i) {
        if (!set.valid[i] || !set.plans[i].covers(query.box)) continue;
        const SpatialBoxPlan& plan=set.plans[i];
        for (unsigned n=0;n<plan.count;++n)
            if (query.test_items(plan.nodes[n])) break;
#ifdef XR_RAIN_BOX_BENCHMARK
        ++rain_box_stats.reused;
#endif
        return;
    }

    // Positive queries may have stopped before visiting the full tree.
    // Keep an existing entry when the new traversal cannot be reused.
    static SpatialBoxPlan plan;
    plan.reset();
    if (!plan.collect(query,query.space->m_root,query.space->m_center,query.space->m_bounds))
        return;
    if (plan.count>SpatialBoxPlan::capacity) {
#ifdef XR_RAIN_BOX_BENCHMARK
        ++rain_box_stats.overflow;
#endif
        return;
    }
    const unsigned slot=set.next;
    set.plans[slot]=plan;
    set.valid[slot]=true;
    set.next=(slot+1)%ways;
#ifdef XR_RAIN_BOX_BENCHMARK
    ++rain_box_stats.stored;
#endif
}
}

#ifdef XR_RAIN_BOX_BENCHMARK
void xr_rain_box_test_mode(bool enabled,bool audit)
{
    rain_box_enabled=enabled;
    rain_box_audit=audit;
}

RainBoxStats xr_rain_box_test_stats()
{
    return rain_box_stats;
}
#endif
