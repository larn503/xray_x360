#pragma once

namespace spatial_shadow {
    enum Counter { Casters, Receivers, CastDraws, ReceiverUpdates, ReceiverDeferred, ScratchBind, Count };
    extern u64 totals[Count];
    extern bool limited;

    class Clock {
        const Counter counter;
        LARGE_INTEGER start;
    public:
        explicit Clock(Counter value) : counter(value) { QueryPerformanceCounter(&start); }
        ~Clock()
        {
            LARGE_INTEGER end;
            QueryPerformanceCounter(&end);
            totals[counter] += end.QuadPart - start.QuadPart;
        }
    };
}

extern "C" void xr_spatial_shadow_limit(bool enabled);
extern "C" void xr_spatial_shadow_sample(u64* out);
extern "C" void xr_spatial_shadow_discard_scratch(bool enabled);
