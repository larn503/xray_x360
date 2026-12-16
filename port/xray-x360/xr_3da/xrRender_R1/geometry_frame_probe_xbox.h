#pragma once

// Filled on the render thread only while an opt-in frame observer is attached.
namespace xr_geometry_frame_probe {
struct Counters {
    u64 vertexRead, vertexTotal, indexRead, indexTotal;
    u32 vertexMisses, vertexBytes, indexMisses, indexBytes;
};
__declspec(selectany) bool enabled=false;
// The comparative test opts in per visit. Preserve the production memory budget.
__declspec(selectany) bool disableWarm=true;
__declspec(selectany) Counters current={0};
inline u64 clock_if_enabled()
{
    if (!enabled) return 0;
    LARGE_INTEGER time;
    QueryPerformanceCounter(&time);
    return time.QuadPart;
}
}
