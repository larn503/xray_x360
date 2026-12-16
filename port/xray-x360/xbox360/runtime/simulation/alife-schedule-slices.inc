#include "alife-drain-trace.h"

namespace alife_slices {
namespace {
    typedef alife_schedule_trace::Iterator Iterator;

    struct Counters {
        u32 batches, completed, requested, visited, exhausted, cancelled, cancelled_batches;
        u32 continuations, forced_tick, forced_save, busy_save, max_batch_frames;
    } counters;

    u64 budget_ticks;
    bool catchup_enabled;
    u32 catchup_slices;

    const u32 catchup_age = 4;
    u32 remaining, batch_frame;
    u64 first_cycle;
    bool have_cycle, busy;

    #include "alife-respawn-continuation.inc"
    #include "alife-deferred-tick.inc"

    alife_drain::Event drains[alife_drain::Capacity];
    u32 drain_count, drain_dropped;

    struct SlicePredicate {
        u32 quota;
        bool trace, force;
        u64 start, limit;
        mutable u32 visited;
        mutable bool yielded;

        SlicePredicate(u32 count, bool traced, bool forced, u64 budget) :
            quota(count), trace(traced), force(forced), start(alife_work::tick()), limit(budget), visited(0), yielded(false) {}

        bool operator()(Iterator::_iterator& item, u64 cycle, bool) const
        {
            if (!have_cycle) {
                first_cycle = cycle;
                have_cycle = true;
            }
            // Each call to the stock iterator advances its cycle. All slices
            // of this batch still treat entries visited by earlier slices as visited.
            if (respawn.object) {
                yielded = true;
                return false;
            }
            if (visited == quota || item->second->m_schedule_counter - first_cycle <= cycle - first_cycle)
                return false;
            if (!force && visited && alife_work::tick() - start >= limit) {
                yielded = true;
                return false;
            }
            ++visited;
            item->second->m_schedule_counter = cycle;
            return true;
        }

        void operator()(Iterator::_iterator& item, u64) const
        {
            START_PROFILE("ALife/scheduled/update");
            RespawnContext current(respawn.enabled ? item->second : NULL,item->first,start,force,false);
            if (trace)
                alife_schedule_trace::update_object(item);
            else
                item->second->update();
            STOP_PROFILE
        }
    };

    void run(CALifeUpdateManager& manager, bool force, bool account_frame)
    {
        if (!has_pending() || busy)
            return;
        const bool trace = InterlockedCompareExchange(&alife_work::enabled,0,0) != 0;
        const LONG old_owner = trace ?
            InterlockedExchange(&alife_brain_trace::owner,LONG(GetCurrentThreadId())) : 0;
        const bool catch_up = !force && catchup_enabled && remaining &&
            deferred_tick.oldest_age() >= catchup_age;
        if (catch_up)
            ++catchup_slices;
        const u64 limit = catch_up ? budget_ticks + budget_ticks / 2 : budget_ticks;
        const SlicePredicate predicate(remaining,trace,force,limit);
        const bool resumed = respawn.object != NULL;
        busy = true;
        CALifeScheduleRegistry& registry = manager.scheduled();
        continue_respawn(registry,predicate.start,force,trace);
        const bool budget_reached = !force && alife_work::tick() - predicate.start >= predicate.limit;
        const bool defer = respawn.object || (resumed && remaining && budget_reached);
        const u32 visited = remaining && !defer ? static_cast<Iterator&>(registry).update(predicate) : 0;
        busy = false;
        remaining -= visited;
        counters.visited += visited;
        if (!defer && !predicate.yielded && !respawn.object) {
            counters.exhausted += remaining;
            remaining = 0;
            ++counters.completed;
            const u32 frames = Device.dwFrame - batch_frame + 1;
            if (frames > counters.max_batch_frames)
                counters.max_batch_frames = frames;
        }
        if (trace) {
            InterlockedExchange(&alife_brain_trace::owner,old_owner);
            if (account_frame)
                alife_work::frame.scheduled += alife_work::tick() - predicate.start;
        }
    }

    struct Driver : pureFrame {
        CALifeUpdateManager* manager;
        bool armed;
        u32 last_frame;

        virtual void OnFrame()
        {
            // The device runs seqFrameMT after seqParallel on the same worker
            // (or in the same synchronous fallback) and joins it before the next frame.
            if (!manager || last_frame == Device.dwFrame || Device.Paused())
                return;
            if (has_pending()) {
                last_frame = Device.dwFrame;
                ++counters.continuations;
                run(*manager,false,true);
            } else if (deferred_tick.count) {
                last_frame = Device.dwFrame;
                deferred_tick.resume(*manager);
            }
        }
    } driver;

    void force_tick(CALifeUpdateManager& manager, u32 queued, u32 age)
    {
        ++counters.forced_tick;
        const bool trace = InterlockedCompareExchange(&alife_work::enabled,0,0) != 0;
        if (!trace || drain_count == alife_drain::Capacity) {
            if (trace)
                ++drain_dropped;
            run(manager,true,true);
            return;
        }
        alife_drain::Event& sample = drains[drain_count++];
        sample.frame = Device.dwFrame;
        sample.queued = queued;
        sample.age = age;
        sample.remaining = remaining;
        sample.respawner = respawn.object ? respawn.id : u32(-1);
        const u64 start = alife_work::tick();
        run(manager,true,true);
        sample.ticks = alife_work::tick() - start;
    }

    void attach(CALifeUpdateManager* manager)
    {
        if (!budget_ticks)
            return;
        R_ASSERT(!driver.manager);
        driver.manager = manager;
        driver.armed = false;
        Device.seqFrameMT.Add(&driver,REG_PRIORITY_LOW);
    }

    void reset(CALifeUpdateManager* manager)
    {
        if (driver.manager != manager)
            return;
        if (has_pending()) {
            if (respawn.object) {
                respawn.object = NULL;
                ++respawn.cancelled;
            }
            counters.cancelled += remaining;
            ++counters.cancelled_batches;
            remaining = 0;
        }
        have_cycle = false;
        deferred_tick.discard();
        driver.armed = false;
    }

    void detach(CALifeUpdateManager* manager)
    {
        if (driver.manager != manager)
            return;
        reset(manager);
        Device.seqFrameMT.Remove(&driver);
        driver.manager = NULL;
    }

    void arm(CALifeUpdateManager* manager)
    {
        if (driver.manager == manager)
            driver.armed = true;
    }

    bool before_next(CALifeUpdateManager* manager)
    {
        if (driver.manager != manager)
            return true;
        const bool pending = has_pending();
        const u32 queued = deferred_tick.count;
        const u32 age = deferred_tick.oldest_age();
        if (driver.armed && !deferred_tick.admit(pending))
            return false;
        if (pending)
            force_tick(*manager,queued,age);
        return true;
    }

    bool start(CALifeUpdateManager* manager)
    {
        if (driver.manager != manager || !driver.armed || !g_mt_config.test(mtALife) || Device.Paused())
            return false;
        R_ASSERT(!busy && !has_pending());
        const u32 quota = manager->scheduled().objects_per_update();
        if (!quota)
            return true;
        ++counters.batches;
        counters.requested += quota;
        remaining = quota;
        have_cycle = false;
        driver.last_frame = batch_frame = Device.dwFrame;
        run(*manager,false,false);
        return true;
    }
}
}

extern "C" void xr_alife_slice_enable(bool enabled)
{
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    alife_slices::budget_ticks = enabled ? u64(hz.QuadPart) / 125 : 0;
    ZeroMemory(&alife_slices::counters,sizeof(alife_slices::counters));
}

extern "C" void xr_alife_slice_limit(u32 milliseconds)
{
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    alife_slices::budget_ticks = u64(hz.QuadPart) * milliseconds / 1000;
}

extern "C" void xr_alife_catchup_enable(bool enabled)
{
    alife_slices::catchup_enabled = enabled;
    alife_slices::catchup_slices = 0;
}

extern "C" u32 xr_alife_catchup_count()
{
    return alife_slices::catchup_slices;
}

extern "C" void xr_alife_drain_reset()
{
    alife_slices::drain_count = alife_slices::drain_dropped = 0;
}

extern "C" u32 xr_alife_drain_copy(alife_drain::Event* out, u32& dropped)
{
    using namespace alife_slices;
    CopyMemory(out,drains,drain_count * sizeof(drains[0]));
    dropped = drain_dropped;
    return drain_count;
}

extern "C" void xr_alife_slice_stats(u32 (&out)[13])
{
    using namespace alife_slices;
    out[0] = counters.batches; out[1] = counters.completed; out[2] = counters.requested;
    out[3] = counters.visited; out[4] = counters.exhausted; out[5] = counters.cancelled;
    out[6] = counters.cancelled_batches; out[7] = counters.continuations; out[8] = counters.forced_tick;
    out[9] = counters.forced_save; out[10] = counters.busy_save; out[11] = counters.max_batch_frames;
    out[12] = remaining;
}

extern "C" void xr_alife_respawn_continuation_enable(bool enabled)
{
    using namespace alife_slices;
    ZeroMemory(&respawn,sizeof(respawn));
    respawn.enabled = enabled;
}

extern "C" void xr_alife_respawn_continuation_stats(u32 (&out)[6])
{
    using namespace alife_slices;
    out[0] = respawn.yields; out[1] = respawn.resumed; out[2] = respawn.finished;
    out[3] = respawn.cancelled; out[4] = respawn.forced_resumes; out[5] = respawn.object != NULL;
}

extern "C" bool xr_alife_respawn_yield(ALife::_OBJECT_ID id)
{
    using namespace alife_slices;
    if (!current_respawn(id) || respawn.forced || respawn.object ||
        alife_work::tick() - respawn.slice_start < budget_ticks)
        return false;
    const CSE_Abstract* object = respawn.current->base();
    if (!object || strcmp(object->name(),"respawn"))
        return false;
    respawn.object = respawn.current;
    respawn.id = id;
    respawn.schedule_token = respawn.current->m_schedule_counter;
    ++respawn.yields;
    return true;
}

extern "C" bool xr_alife_respawn_resuming(ALife::_OBJECT_ID id)
{
    using namespace alife_slices;
    return current_respawn(id) && respawn.resuming;
}

extern "C" void xr_alife_deferred_tick_enable(bool enabled, bool wide = false)
{
    using namespace alife_slices;
    ZeroMemory(&deferred_tick,sizeof(deferred_tick));
    deferred_tick.enabled = enabled;
    deferred_tick.depth = wide ? DeferredTick::MaxDepth : 1u;
}

extern "C" void xr_alife_deferred_tick_stats(u32 (&out)[9])
{
    using namespace alife_slices;
    out[0] = deferred_tick.requests; out[1] = deferred_tick.dispatched;
    out[2] = deferred_tick.parked; out[3] = deferred_tick.served; out[4] = deferred_tick.cancelled;
    out[5] = deferred_tick.saturated; out[6] = deferred_tick.saved; out[7] = deferred_tick.max_wait;
    out[8] = deferred_tick.count;
}

extern "C" void xr_alife_deferred_queue_stats(u32 (&out)[2])
{
    out[0] = alife_slices::deferred_tick.high_water;
    out[1] = alife_slices::deferred_tick.age_limited;
}

extern "C" void xr_alife_slice_before_save(CALifeStorageManager* storage)
{
    using namespace alife_slices;
    if (!driver.manager || static_cast<CALifeStorageManager*>(driver.manager) != storage || (!has_pending() && !deferred_tick.count))
        return;
    // A script may save from within an object callback. Preserve the stock
    // mid-update snapshot in that case and do not reenter the active iterator.
    if (busy || deferred_tick.updating) {
        ++counters.busy_save;
        return;
    }
    ++counters.forced_save;
    run(*driver.manager,true,true);
    while (deferred_tick.count) {
        ++deferred_tick.saved;
        deferred_tick.resume(*driver.manager);
        run(*driver.manager,true,true);
    }
}
