    // One partially completed offline respawner can own this batch at a time.
    // Its pointer is an identity check only until the current registry resolves it.
    struct RespawnContinuation {
        CSE_ALifeSchedulable* object;
        CSE_ALifeSchedulable* current;
        ALife::_OBJECT_ID id, current_id;
        u64 slice_start, schedule_token;
        DWORD thread;
        bool forced, resuming, enabled;
        u32 yields, resumed, finished, cancelled, forced_resumes;
    } respawn;

    bool has_pending()
    {
        return remaining || respawn.object;
    }

    struct RespawnContext {
        RespawnContext(CSE_ALifeSchedulable* object, ALife::_OBJECT_ID id, u64 started, bool force, bool resume)
        {
            respawn.current = object;
            respawn.current_id = id;
            respawn.slice_start = started;
            respawn.thread = object ? GetCurrentThreadId() : 0;
            respawn.forced = force;
            respawn.resuming = resume;
        }

        ~RespawnContext()
        {
            respawn.current = NULL;
            respawn.thread = 0;
            respawn.resuming = false;
        }
    };

    bool current_respawn(ALife::_OBJECT_ID id)
    {
        return respawn.enabled && respawn.current && respawn.current_id == id &&
               respawn.thread == GetCurrentThreadId();
    }

    void continue_respawn(CALifeScheduleRegistry& registry, u64 started, bool force, bool trace)
    {
        if (!respawn.object)
            return;
        CSE_ALifeSchedulable* saved = respawn.object;
        respawn.object = NULL;
        if (registry.object(respawn.id,true) != saved || saved->m_schedule_counter != respawn.schedule_token) {
            ++respawn.cancelled;
            return;
        }
        RespawnContext current(saved,respawn.id,started,force,true);
        ++respawn.resumed;
        if (force)
            ++respawn.forced_resumes;
        if (trace) {
            respawn_spawn_trace::Scope sample(respawn_spawn_trace::Respawn);
            saved->update();
        } else {
            saved->update();
        }
        if (!respawn.object)
            ++respawn.finished;
    }
