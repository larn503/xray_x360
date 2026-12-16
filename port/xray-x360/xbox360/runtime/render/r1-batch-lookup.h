#pragma once

namespace r1_batch_lookup {
    enum Field {
        MatrixCalls, CacheHits, Checked, Different, MatrixTicks,
        SortedCalls, ConsecutiveDepth, SortedTicks,
        ParticleCalls, ParticleTicks, SkeletonCalls, BoneTicks, Fields
    };

    extern "C" void xr_r1_batch_mode(unsigned mode);
    extern "C" void xr_r1_batch_scope(bool active);
    extern "C" void xr_r1_batch_invalidate();
    extern "C" void xr_r1_batch_reset();
    extern "C" void xr_r1_batch_sample(u64 (&out)[Fields]);
}
