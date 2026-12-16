#pragma once

namespace r1_cell_cache {
static u32 inactive_memory_reserve = 16u*1024*1024;

static void update_with_memory_reserve(const Fvector& position)
{
    update(position);
    if (!has_center || frozen || Device.dwFrame%30) return;

    MEMORYSTATUS memory = {sizeof(MEMORYSTATUS)};
    GlobalMemoryStatus(&memory);
    const u32 available = memory.dwAvailPhys;
    if (available >= inactive_memory_reserve) return;
    // Limit the amount reclaimed at each check to avoid making eviction a long frame.
    const u32 target = _min(inactive_memory_reserve, available+4u*1024*1024);
    const u32 reclaimed = reclaim_for_menu(target);
    if (reclaimed)
        Msg("XCEL_INACTIVE_TRIM free=%u target=%u reserve=%u reclaimed=%u",
            available,target,inactive_memory_reserve,reclaimed);
}
}
