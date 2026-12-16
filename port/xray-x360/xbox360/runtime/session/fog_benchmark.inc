    enum { fog_settle_frames = 120, fog_measure_frames = 120, fog_windows = 2, fog_sites = 4 };
    unsigned fog_site;

    void fog_place(CActor& actor, Fvector& position)
    {
        const char* labels[] = {"village", "military_checkpoint", "bandit_atp", "mutants"};
        record("FOG_SITE site=%u name=%s x=%.3f y=%.3f z=%.3f\n", fog_site, labels[fog_site],
            position.x, position.y, position.z);
        teleport(actor, position, .2f);
        fog_frame = fog_window = fog_settle = 0;
        fog_previous = 0;
        fog_turned = false;
        first_counts = xr_session_observe_xbox::snapshot();
    }
    u32 fog_frame, fog_window, fog_settle, fog_minimum;
    u64 fog_previous, fog_times[fog_measure_frames], fog_geometry[4], fog_dynamic[11];
    Fvector fog_start_direction;
    bool fog_turned;

    void fog_benchmark_frame(CLevel* level, CActor* actor, u64 now)
    {
        if (!valid_actor(level, actor) || Device.dwPrecacheFrame)
            return;
        if (bool(ai().get_alife()) == fog_no_alife || !*level->name() ||
            xr_strcmp(*level->name(), "l01_escape") || !actor->g_Alive()) {
            record("FOG_ROUTE_FAILURE reason=session\n");
            valid_frames = false;
            stop(actor);
            return;
        }
        if (!running) {
            running = level_actor_ready = player_ready = true;
            fog_site = 0;
            fog_window = 0;
            spatial_walk_started = false;
            spatial_walk_leg = 0;
            stage("cordon_fog_player_ready", cycle);
            Fvector position;
            position.set(-201.5f, -19.92f, -147.5f);
            fog_place(*actor, position);
            return;
        }
        if (fog_window == fog_windows) {
            if (!fog_site && spatial_walk_leg < spatial_walk_legs) {
                spatial_walk_frame(actor, now);
                return;
            }
            if (++fog_site == fog_sites) {
                stop(actor);
                return;
            }
            const CordonStop& point = cordonStops[fog_site - 1];
            Fvector position;
            position.set(point.x, point.y + .15f, point.z);
            fog_place(*actor, position);
            return;
        }
        Fvector anchor;
        if (!fog_site)
            anchor.set(-201.5f, -19.92f, -147.5f);
        else {
            const CordonStop& point = cordonStops[fog_site - 1];
            anchor.set(point.x, point.y, point.z);
        }
        const unsigned sample = fog_site * fog_windows + fog_window;
        if (fog_settle < fog_settle_frames) {
            ++fog_settle;
            return;
        }
        if (!fog_previous) {
            fog_start_direction = Device.vCameraDirection;
            fog_minimum = u32(-1);
            geometry_io_sample(fog_geometry);
            xr_cordon_dynamic_profile(fog_dynamic);
            const CEnvDescriptorMixer& environment = g_pGamePersistent->Environment().CurrentEnv;
            record("FOG_WEATHER window=%u far=%.3f near=%.3f end=%.3f\n", sample,
                environment.far_plane, environment.fog_near, environment.fog_far);
            float near_distance = environment.fog_near;
            float far_distance = environment.fog_far;
            xr_spatial_fog_range(near_distance, far_distance);
            const SpatialLevelProfile* profile = xr_spatial_level_profile();
            record("FOG_EFFECTIVE window=%u near=%.3f end=%.3f fade=%.3f configured=%u\n",
                sample, near_distance, far_distance, profile ? profile->fade : 0.f, unsigned(profile != 0));
            xr_cordon_spatial_scene_query(actor->Position().x, actor->Position().z);
            xr_cordon_spatial_cover(actor->Position().x, actor->Position().z, sample);
            LARGE_INTEGER start;
            QueryPerformanceCounter(&start);
            fog_previous = start.QuadPart;
            spatial_frame_profile.begin(fog_previous);
            return;
        }
        if (now <= fog_previous)
            return;
        const u64 interval = now - fog_previous;
        fog_times[fog_frame++] = interval;
        spatial_frame_profile.add(now, interval);
        fog_previous = now;
        MEMORYSTATUS memory = {sizeof(memory)};
        GlobalMemoryStatus(&memory);
        fog_minimum = _min(fog_minimum, u32(memory.dwAvailPhys));
        if (fog_frame == fog_measure_frames / 2)
            fog_turned = fog_start_direction.dotproduct(Device.vCameraDirection) < -.95f;
        actor->cam_Active()->Set(.2f + (2.f * PI * float(fog_frame) / fog_measure_frames), 0.f, 0.f);
        ++completed;
        if (fog_frame != fog_measure_frames)
            return;

        u32 over33 = 0, over100 = 0;
        for (u32 i = 0; i < fog_measure_frames; ++i) {
            over33 += fog_times[i] * 30 > u64(frequency.QuadPart);
            over100 += fog_times[i] * 10 > u64(frequency.QuadPart);
        }
        std::sort(fog_times, fog_times + fog_measure_frames);
        u64 geometry[4], dynamic[11];
        geometry_io_sample(geometry);
        xr_cordon_dynamic_profile(dynamic);
        last_counts = xr_session_observe_xbox::snapshot();
        const bool position_ok = actor->Position().distance_to_sqr(anchor) < 4.f;
        if (!position_ok) record("FOG_END_POSITION window=%u x=%.3f y=%.3f z=%.3f\n", sample,
            actor->Position().x, actor->Position().y, actor->Position().z);
        const bool updates = last_counts.values[0] > first_counts.values[0];
        record("FOG_WINDOW window=%u frames=%u hz=%I64d p50=%I64u p95=%I64u worst=%I64u over33=%u over100=%u min_free=%u geometry_reads=%I64u geometry_bytes=%I64u geometry_ticks=%I64u candidates=%I64u submissions=%I64u turn=%u position=%u updates=%u\n",
            sample, unsigned(fog_measure_frames), frequency.QuadPart,
            fog_times[(fog_measure_frames-1)/2], fog_times[(95*fog_measure_frames+99)/100-1],
            fog_times[fog_measure_frames-1], over33, over100, fog_minimum,
            geometry[0]-fog_geometry[0], geometry[1]-fog_geometry[1], geometry[2]-fog_geometry[2],
            dynamic[9]-fog_dynamic[9], dynamic[10]-fog_dynamic[10],
            unsigned(fog_turned), unsigned(position_ok), unsigned(updates));
        spatial_frame_profile.end("turn", sample, frequency.QuadPart);
        captures_ok = capture(300 + sample) && captures_ok;
        valid_frames = valid_frames && position_ok && fog_turned && updates && captures_ok;
        ++finished_visits;
        ++fog_window;
        fog_frame = fog_settle = 0;
        fog_previous = 0;
        fog_turned = false;
        if (!valid_frames)
            stop(actor);
    }
