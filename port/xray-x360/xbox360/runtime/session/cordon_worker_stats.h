#ifndef CORDON_WORKER_STATS_H
#define CORDON_WORKER_STATS_H

namespace cordon_worker {
enum Counter {
    Frames, WorkerFrames, FallbackFrames, InvalidStamps, ParallelCalls, SameProcessor,
    Release, Yield, WorkerStart, Parallel, FrameMT, Join,
    JoinStartup, JoinParallel, JoinFrameMT, JoinHandoff, Count
};
}

extern "C" void xr_cordon_worker_configure(bool skipYield);
extern "C" void xr_cordon_worker_sample(u64* out);
extern "C" void xr_cordon_worker_set_placement(bool separate);

#endif
