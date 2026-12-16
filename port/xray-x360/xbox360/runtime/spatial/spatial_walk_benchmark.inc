    enum { spatial_walk_legs = 4, spatial_walk_samples = 4096 };
    u32 spatial_walk_leg;
    u32 spatial_walk_frames;
    u32 spatial_walk_min_free;
    u64 spatial_walk_last_tick;
    u64 spatial_walk_last_progress;
    u64 spatial_walk_geometry[4];
    u64 spatial_walk_times[spatial_walk_samples];
    float spatial_walk_best;
    float spatial_walk_max_lateral;
    bool spatial_walk_started;

    void spatial_walk_stop(CActor* actor, const char* reason)
    {
        const Fvector& position = actor->Position();
        record("CORDON_SPATIAL_WALK_FAIL leg=%u frames=%u reason=%s x=%.4f y=%.4f z=%.4f\n",
            spatial_walk_leg, spatial_walk_frames, reason, position.x, position.y, position.z);
        valid_frames = false;
        stop(actor);
    }

    void spatial_walk_frame(CActor* actor, u64 now)
    {
        const float west = -202.f, east = -162.f, center_z = -147.5f;
        if (!spatial_walk_started) {
            Fvector start;
            start.set(west + .5f, -19.92f, center_z);
            teleport(*actor, start, PI_DIV_2);
            spatial_walk_started = true;
            spatial_walk_leg = spatial_walk_frames = 0;
            spatial_walk_last_tick = 0;
            return;
        }
        const bool eastbound = (spatial_walk_leg & 1) == 0;
        const float target_x = eastbound ? east - .75f : west + .75f;
        const Fvector& position = actor->Position();
        const float lateral = _abs(position.z - center_z);
        if (!(position.x > west - 1.5f && position.x < east + 1.5f &&
              lateral < 2.75f && position.y > -22.f && position.y < -18.f)) {
            spatial_walk_stop(actor, "outside_clear_corridor");
            return;
        }
        const float remaining = eastbound ? target_x - position.x : position.x - target_x;
        const float forward = _max(0.f, remaining);
        const float distance = _sqrt(forward * forward + lateral * lateral);
        if (spatial_walk_last_tick && now > spatial_walk_last_tick) {
            if (spatial_walk_frames == spatial_walk_samples) {
                spatial_walk_stop(actor, "sample_limit");
                return;
            }
            const u64 interval = now - spatial_walk_last_tick;
            spatial_walk_times[spatial_walk_frames++] = interval;
            spatial_frame_profile.add(now, interval);
            MEMORYSTATUS memory = {sizeof(memory)};
            GlobalMemoryStatus(&memory);
            spatial_walk_min_free = _min(spatial_walk_min_free, u32(memory.dwAvailPhys));
            spatial_walk_max_lateral = _max(spatial_walk_max_lateral, lateral);
            if (distance < spatial_walk_best - .15f) {
                spatial_walk_best = distance;
                spatial_walk_last_progress = now;
            } else if (now - spatial_walk_last_progress > 8 * u64(frequency.QuadPart)) {
                spatial_walk_stop(actor, "no_progress");
                return;
            }
        } else if (!spatial_walk_last_tick) {
            spatial_walk_frames = 0;
            spatial_walk_min_free = u32(-1);
            spatial_walk_best = distance;
            spatial_walk_max_lateral = lateral;
            spatial_walk_last_progress = now;
            geometry_io_sample(spatial_walk_geometry);
            spatial_frame_profile.begin(now);
        }
        spatial_walk_last_tick = now;
        if (remaining > .5f || lateral > .70f) {
            // Contacts can deflect the actor. Steer back before continuing
            // the leg; the ordinary movement and collision code stays active.
            const float advance = lateral > 1.0f ? .45f : 2.f;
            const float aim_x = _max(-advance, _min(advance, target_x - position.x));
            actor->cam_Active()->Set(atan2f(aim_x, center_z - position.z), 0.f, 0.f);
            if (!holding) {
                actor->IR_OnKeyboardPress(kFWD);
                holding = true;
            }
            actor->IR_OnKeyboardHold(kFWD);
            return;
        }

        actor->IR_OnKeyboardRelease(kFWD);
        holding = false;
        if (spatial_walk_frames < 15) {
            spatial_walk_stop(actor, "incomplete_leg");
            return;
        }
        u64 geometry[4];
        geometry_io_sample(geometry);
        unsigned over100 = 0;
        for (unsigned i = 0; i < spatial_walk_frames; ++i)
            over100 += spatial_walk_times[i] * 10 > u64(frequency.QuadPart);
        std::sort(spatial_walk_times, spatial_walk_times + spatial_walk_frames);
        record("CORDON_SPATIAL_WALK leg=%u frames=%u hz=%I64d p95=%I64u worst=%I64u over100=%u min_free=%u geometry_reads=%I64u geometry_bytes=%I64u geometry_ticks=%I64u x=%.4f z=%.4f max_lateral=%.3f\n",
            spatial_walk_leg, spatial_walk_frames, frequency.QuadPart,
            spatial_walk_times[(95 * spatial_walk_frames + 99) / 100 - 1],
            spatial_walk_times[spatial_walk_frames - 1], over100, spatial_walk_min_free,
            geometry[0] - spatial_walk_geometry[0], geometry[1] - spatial_walk_geometry[1],
            geometry[2] - spatial_walk_geometry[2], position.x, position.z, spatial_walk_max_lateral);
        spatial_frame_profile.end("walk", spatial_walk_leg, frequency.QuadPart);
        captures_ok = capture(310 + spatial_walk_leg) && captures_ok;
        ++spatial_walk_leg;
        ++finished_visits;
        spatial_walk_last_tick = 0;
        if (!captures_ok)
            stop(actor);
    }
