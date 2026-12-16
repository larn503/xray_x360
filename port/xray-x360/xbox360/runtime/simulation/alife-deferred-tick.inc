    struct DeferredTick {
        enum { MaxDepth = 3, ExpandUntilAge = 8 };

        bool enabled, replaying, updating;
        u32 depth, count, head, frames[MaxDepth], high_water;
        u32 requests, dispatched, parked, served, cancelled;
        u32 saturated, saved, max_wait, age_limited;

        u32 oldest_age() const
        {
            return count ? Device.dwFrame - frames[head] : 0;
        }

        void park()
        {
            frames[(head + count) % MaxDepth] = Device.dwFrame;
            ++count;
            if (count > high_water)
                high_water = count;
            ++parked;
        }

        void take()
        {
            const u32 wait = oldest_age();
            --count;
            head = (head + 1) % MaxDepth;
            if (wait > max_wait)
                max_wait = wait;
            ++served;
        }

        void discard()
        {
            cancelled += count;
            count = head = 0;
        }

        bool admit(bool busy_batch)
        {
            if (!enabled)
                return true;
            if (!replaying) {
                ++requests;
                if (busy_batch && !Device.Paused() && g_mt_config.test(mtALife) && count < depth) {
                    if (!count || oldest_age() < ExpandUntilAge) {
                        park();
                        return false;
                    }
                    ++age_limited;
                }
                if (count) {
                    // Dispatch the oldest request. The arrival occupies its slot.
                    take();
                    park();
                    if (busy_batch)
                        ++saturated;
                }
            }
            ++dispatched;
            return true;
        }

        void resume(CALifeUpdateManager& manager)
        {
            take();
            replaying = true;
            manager.update();
            replaying = false;
        }
    } deferred_tick;

    struct UpdateScope {
        bool previous;

        explicit UpdateScope(bool owned) : previous(deferred_tick.updating)
        {
            if (owned && deferred_tick.enabled)
                deferred_tick.updating = true;
        }

        ~UpdateScope()
        {
            deferred_tick.updating = previous;
        }
    };
