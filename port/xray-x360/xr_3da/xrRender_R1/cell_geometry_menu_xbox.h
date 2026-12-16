#pragma once
#include "menu_memory_xbox.h"

namespace r1_cell_cache {
static u32 reclaim_for_menu(u32 target_available)
{
    MEMORYSTATUS memory={sizeof(MEMORYSTATUS)};
    GlobalMemoryStatus(&memory);
    if (memory.dwAvailPhys >= target_available) return 0;

    u32 retained=0;
    for (u32 i=0;i<residents.size();++i)
        if (residents[i].retained && !residents[i].active)
            retained+=ranges[i].bytes();
    const u32 initial=retained;
    while (retained && memory.dwAvailPhys < target_available && evict_farthest(retained))
        GlobalMemoryStatus(&memory);
    return initial-retained;
}
}
