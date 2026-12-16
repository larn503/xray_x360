#include "cordon_worker_stats.h"
#include "worker_callbacks.inc"

namespace cordon_worker {
namespace {
struct Work {
    u64 start, parallelEnd, end;
    u32 calls, processor;
    worker_callbacks::Frame callbacks;
};

// Work is written and consumed under mt_csEnter. Only the main thread
// updates totals, so sampling does not acquire a lock or wait for the worker.
Work work;
u64 totals[Count];
bool enabled, skipYield, separateCore;

u64 tick()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

void run(CRenderDevice& device)
{
    if (enabled) {
        work.processor = GetCurrentProcessorNumber();
        work.start = tick();
    }
    const bool profiling=InterlockedCompareExchange(&worker_callbacks::active,0,0)!=0;
    work.callbacks.count=work.callbacks.measured=work.callbacks.dropped=0;
    u32 index = 0;
    for (; index < device.seqParallel.size(); ++index) {
        if (!profiling) {
            device.seqParallel[index]();
            continue;
        }
        const worker_callbacks::Memento memento(device.seqParallel[index].GetMemento());
        const u64 first=tick();
        device.seqParallel[index]();
        const u64 last=tick();
        worker_callbacks::record(work.callbacks,index,memento.address(),first,last);
    }
    device.seqParallel.clear_not_free();
    if (enabled)
        work.parallelEnd = tick();
    device.seqFrameMT.Process(rp_Frame);
    if (enabled) {
        work.end = tick();
        work.calls = index;
    }
}

u64 overlap(u64 first, u64 last, u64 stageStart, u64 stageEnd)
{
    const u64 from = first > stageStart ? first : stageStart;
    const u64 to = last < stageEnd ? last : stageEnd;
    return to > from ? to - from : 0;
}

void finish(bool fallback, u32 mainProcessor, u64 release, u64 yielding, u64 resumed,
            u64 waiting, u64 joined)
{
    ++totals[Frames];
    ++totals[fallback ? FallbackFrames : WorkerFrames];
    totals[ParallelCalls] += work.calls;
    if (!fallback && work.processor == mainProcessor)
        ++totals[SameProcessor];
    if (!(release <= yielding && yielding <= resumed && resumed <= waiting && waiting <= joined &&
          release <= work.start && work.start <= work.parallelEnd && work.parallelEnd <= work.end &&
          (fallback ? joined <= work.start : work.end <= joined))) {
        ++totals[InvalidStamps];
        return;
    }
    totals[Release] += yielding - release;
    totals[Yield] += resumed - yielding;
    totals[WorkerStart] += fallback ? 0 : work.start - release;
    totals[Parallel] += work.parallelEnd - work.start;
    totals[FrameMT] += work.end - work.parallelEnd;
    const u64 join = joined - waiting;
    const u64 startup = overlap(waiting, joined, release, work.start);
    const u64 parallel = overlap(waiting, joined, work.start, work.parallelEnd);
    const u64 frameMT = overlap(waiting, joined, work.parallelEnd, work.end);
    worker_callbacks::collect(work.callbacks,waiting,joined);
    totals[Join] += join;
    totals[JoinStartup] += startup;
    totals[JoinParallel] += parallel;
    totals[JoinFrameMT] += frameMT;
    totals[JoinHandoff] += join - startup - parallel - frameMT;
}
}
}

extern "C" void xr_cordon_worker_configure(bool skipYield)
{
    // Called before Device starts the worker.
    cordon_worker::enabled = true;
    cordon_worker::skipYield = skipYield;
}

extern "C" void xr_cordon_worker_set_placement(bool separate)
{
    cordon_worker::separateCore = separate;
}

extern "C" void xr_cordon_worker_sample(u64* out)
{
    CopyMemory(out, cordon_worker::totals, sizeof(cordon_worker::totals));
}
