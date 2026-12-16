#include "level-gc-mark.inc"
#include "level-gc-atomic.inc"
extern "C" { unsigned xr_level_mark_trace; }

namespace level_gc_profile {
    enum { Phases = 7, Kept = 4 };
    struct Phase {
        u32 calls;
        u64 ticks;
    };
    struct Sample {
        u32 frame;
        u64 start, ticks;
        Phase phase[Phases];
        level_gc_mark::Request marks;
    };

    volatile LONG measuring, active_thread, overlap;
    Sample current, slow[Kept];
    Phase totals[Phases];
    u32 calls, cycles, request_min, request_max, heap_peak;
    u64 spent;

    void begin(bool enabled)
    {
        if (!enabled || active_thread) return;
        ZeroMemory(slow,sizeof(slow));
        if (level_gc_atomic::enabled) level_gc_atomic::reset();
        if (xr_level_mark_trace) level_gc_mark::reset();
        ZeroMemory(totals,sizeof(totals));
        calls = cycles = request_max = heap_peak = 0;
        request_min = u32(-1);
        spent = 0;
        overlap = 0;
        InterlockedExchange(&measuring,1);
    }

    bool active_on_thread()
    {
        return active_thread && DWORD(active_thread) == GetCurrentThreadId();
    }

    void step(unsigned phase, u64 elapsed)
    {
        ++current.phase[phase].calls;
        current.phase[phase].ticks += elapsed;
    }

    template <typename Recorder>
    void finish(LPCSTR kind, Recorder record)
    {
        if (!InterlockedExchange(&measuring,0)) return;
        if (active_thread) {
            record("XCEL_VILLAGE_GC_PENDING phase=%s\n",kind);
            return;
        }
        record("XCEL_VILLAGE_GC phase=%s calls=%u cycles=%u overlap=%d pending=%u ticks=%I64u propagate=%I64u atomic=%I64u strings=%I64u objects=%I64u finalizers=%I64u pause=%I64u full_gc=%I64u\n",
            kind,calls,cycles,overlap,0u,spent,totals[1].ticks,totals[5].ticks,
            totals[2].ticks,totals[3].ticks,totals[4].ticks,totals[0].ticks,totals[6].ticks);
        record("XCEL_VILLAGE_GC_BUDGET phase=%s request_min=%u request_max=%u heap_peak_kib=%u\n",
            kind,request_min,request_max,heap_peak);
        if (xr_level_mark_trace) level_gc_mark::print(kind,record);
        if (level_gc_atomic::enabled) level_gc_atomic::print(kind,record);
        for (unsigned i=0; i<Kept && slow[i].ticks; ++i) {
            const Sample& sample = slow[i];
            record("XCEL_VILLAGE_GC_SLOW phase=%s frame=%u ticks=%I64u propagate=%I64u atomic=%I64u strings=%I64u objects=%I64u finalizers=%I64u pause=%I64u atomic_calls=%u\n",
                kind,sample.frame,sample.ticks,sample.phase[1].ticks,sample.phase[5].ticks,
                sample.phase[2].ticks,sample.phase[3].ticks,sample.phase[4].ticks,sample.phase[0].ticks,
                sample.phase[5].calls);
            if (xr_level_mark_trace) {
                const level_gc_mark::Request& request = sample.marks;
                record("XCEL_LUA_MARK_REQUEST phase=%s frame=%u request_ticks=%I64u mark_calls=%u slices=%u max_slice=%I64u max_slice_marks=%u max_mark=%I64u max_kind=%u first=%u second=%u\n",
                    kind,sample.frame,sample.ticks,request.marks,request.slices,request.max_slice,
                    request.max_slice_marks,request.mark.ticks,request.mark.kind,request.mark.first,request.mark.second);
            }
        }
    }
}

extern "C" bool xr_level_gc_enter(unsigned frame)
{
    using namespace level_gc_profile;
    if (!measuring) return false;
    if (InterlockedCompareExchange(&active_thread,GetCurrentThreadId(),0)) {
        InterlockedIncrement(&overlap);
        return false;
    }
    ZeroMemory(&current,sizeof(current));
    current.frame = frame;
    current.start = particle_cost::timer();
    return true;
}

extern "C" void xr_level_gc_leave(int finished_cycle, unsigned request, unsigned before, unsigned after)
{
    using namespace level_gc_profile;
    current.ticks = particle_cost::timer()-current.start;
    ++calls;
    request_min = _min(request_min,request);
    request_max = _max(request_max,request);
    heap_peak = _max(heap_peak,_max(before,after));
    if (finished_cycle) ++cycles;
    spent += current.ticks;
    for (unsigned i=0; i<Phases; ++i) {
        totals[i].calls += current.phase[i].calls;
        totals[i].ticks += current.phase[i].ticks;
    }
    for (unsigned i=0; i<Kept; ++i) {
        if (current.ticks <= slow[i].ticks) continue;
        for (unsigned j=Kept-1; j>i; --j) slow[j] = slow[j-1];
        slow[i] = current;
        break;
    }
    InterlockedExchange(&active_thread,0);
}

extern "C" u64 xr_level_gc_slice_begin(unsigned* marks)
{
    *marks = level_gc_profile::current.marks.marks;
    return particle_cost::timer();
}

extern "C" void xr_level_gc_slice_end(u64 start, unsigned marks)
{
    const u64 elapsed = particle_cost::timer()-start;
    level_gc_mark::Request& sample = level_gc_profile::current.marks;
    ++sample.slices;
    if (elapsed > sample.max_slice) {
        sample.max_slice = elapsed;
        sample.max_slice_marks = sample.marks-marks;
    }
}

extern "C" void xr_level_gc_mark_record(unsigned kind, unsigned first, unsigned second, u64 start)
{
    using namespace level_gc_mark;
    const u64 elapsed = particle_cost::timer()-start;
    level_gc_profile::step(1,elapsed);
    Request& sample = level_gc_profile::current.marks;
    Group& group = groups[kind];
    ++sample.marks;
    ++group.calls;
    group.ticks += elapsed;
    const Mark mark = {elapsed,kind,first,second};
    if (elapsed > sample.mark.ticks) sample.mark = mark;
    if (elapsed > group.peak.ticks) {
        group.peak = mark;
        group.frame = level_gc_profile::current.frame;
    }
}

extern "C" u64 xr_level_gc_atomic_begin()
{
    return level_gc_atomic::enabled && level_gc_profile::active_on_thread() ? particle_cost::timer() : 0;
}

extern "C" void xr_level_gc_atomic_record(const u64* parts)
{
    using namespace level_gc_atomic;
    Sample sample = {};
    sample.frame = level_gc_profile::current.frame;
    for (unsigned i=0; i<Count; ++i) {
        sample.ticks[i] = parts[i];
        sample.total += parts[i];
        sum.ticks[i] += parts[i];
    }
    ++calls;
    sum.total += sample.total;
    if (sample.total > peak.total) peak = sample;
}
