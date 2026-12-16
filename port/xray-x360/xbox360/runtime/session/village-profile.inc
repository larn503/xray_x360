#include "village-fixed-eye.inc"
#include "village-admission-probe.inc"

    enum { village_warmup_frames = 120, village_sample_frames = 300, village_max_samples = 4800,
           village_world_warmup_ms = 120000, village_world_sample_ms = 240000 };
    struct VillageProfile {
        u32 fps_limit, frame_sleeps;
        u32 phase, warmup, frames, minimum, reads, draws, server_objects, client_objects;
        u64 tick, world_ready, world_start, restore_tick, save_wait;
        float max_drift, max_eye_drift;
        Fvector anchor, view, checkpoint, eye;
        bool half_turn, timed, saw_half, fixed_eye, admission_probe;
        VillageProfile() : fps_limit(0), frame_sleeps(0), phase(0), warmup(0), frames(0), tick(0), world_ready(0), world_start(0),
            restore_tick(0), save_wait(0), timed(false), fixed_eye(false) {}
    } village_profile;

    static u32 village_input_crc(LPCSTR alias, LPCSTR name)
    {
        IReader* reader = FS.r_open(alias, name);
        if (!reader) return 0;
        const u32 digest = crc32(reader->pointer(),reader->length());
        FS.r_close(reader);
        return digest;
    }

    void village_profile_complete(CActor* actor)
    {
        last_counts = xr_session_observe_xbox::snapshot();
        record("XCEL_VILLAGE_COMPLETE alife=%u windows=2 ok=%u\n",unsigned(!fog_no_alife),unsigned(valid_frames));
        u32 info_tokens[3];
        xr_alife_info_text_stats(info_tokens);
        record("XCEL_VILLAGE_INFO_TEXT verified_found=%u verified_missing=%u large_or_null_queries=%u\n",
            info_tokens[0],info_tokens[1],info_tokens[2]);
        u32 story_checks[3];
        xr_cordon_story_info_stats(story_checks);
        record("XCEL_VILLAGE_STORY_INFO verified_found=%u verified_missing=%u declined=%u\n",
            story_checks[0],story_checks[1],story_checks[2]);
        u32 slices[13];
        xr_alife_slice_stats(slices);
        record("XCEL_VILLAGE_SLICE_TOTAL started=%u completed=%u requested=%u visited=%u exhausted=%u cancelled=%u cancelled_batches=%u continuations=%u forced_tick=%u forced_save=%u busy_save=%u max_age=%u pending=%u\n",
            slices[0],slices[1],slices[2],slices[3],slices[4],slices[5],slices[6],slices[7],
            slices[8],slices[9],slices[10],slices[11],slices[12]);
        u32 respawn_continue[6];
        xr_alife_respawn_continuation_stats(respawn_continue);
        record("XCEL_RESPAWN_OVERLAY loads=%u\n",xr_alife_respawn_overlay_loads());
        record("XCEL_VILLAGE_RESPAWN_CONTINUATION yielded=%u resumed=%u finished=%u cancelled=%u forced=%u pending=%u\n",
            respawn_continue[0],respawn_continue[1],respawn_continue[2],respawn_continue[3],
            respawn_continue[4],respawn_continue[5]);
        u32 deferred[9];
        xr_alife_deferred_tick_stats(deferred);
        u32 queue_stats[2];
        xr_alife_deferred_queue_stats(queue_stats);
        record("XCEL_VILLAGE_ALIFE_CATCHUP slices=%u\n",xr_alife_catchup_count());
        record("XCEL_VILLAGE_ALIFE_QUEUE high_water=%u age_limited=%u\n",queue_stats[0],queue_stats[1]);
        record("XCEL_VILLAGE_DEFERRED_TOTAL requests=%u dispatched=%u parked=%u served=%u cancelled=%u saturated=%u saved=%u max_wait=%u pending=%u\n",
            deferred[0],deferred[1],deferred[2],deferred[3],deferred[4],deferred[5],deferred[6],deferred[7],deferred[8]);
        r1_dds_ahead::Stats warm;
        xr_dds_ahead_stats(&warm);
        record("XCEL_DDS_AHEAD_TOTAL candidates=%u queued=%u ready=%u failed=%u replaced=%u misses=%u stream_hits=%u full_hits=%u checked=%u different=%u stopped=%u resident=%u peak=%u bytes=%I64u read_ticks=%I64u\n",
            warm.candidates,warm.queued,warm.ready,warm.failed,warm.replaced,warm.misses,warm.stream_hits,warm.full_hits,
            warm.checked,warm.different,warm.stopped,warm.resident_bytes,warm.peak_bytes,warm.read_bytes,warm.read_ticks);
        // Retain both measurement windows even if Startup fails to return.
        if (write_trace()) stage("cordon_village_trace_saved",cycle);
        else stage_error = true;
        finished_visits = 1;
        stop(actor);
    }

    void village_profile_finish(CActor* actor, u64 now)
    {
        VillageProfile& v = village_profile;
        if (!fog_no_alife && valid_frames && fog_flag("game:\\cordon_cell_village_save_load.flag")) {
            const bool pending_save = fog_flag("game:\\cordon_alife_slice_save_pending.flag");
            u32 slices[13];
            xr_alife_slice_stats(slices);
            if (pending_save && !slices[12]) {
                if (!v.save_wait)
                    v.save_wait = now;
                if (now - v.save_wait < u64(frequency.QuadPart) * 8)
                    return;
                record("XCEL_VILLAGE_SLICE_SAVE failure=no_pending_batch\n");
                valid_frames = false;
                village_profile_complete(actor);
                return;
            }
            record("XCEL_VILLAGE_SLICE_SAVE pending=%u targeted=%u\n",slices[12],unsigned(pending_save));
            InterlockedExchange(&cordon_restore_done,0);
            v.checkpoint = actor->Position();
            v.restore_tick = now;
            Console->Execute("save cordon_route");
            stage("cordon_village_save_requested",cycle);
            Console->Execute("load cordon_route");
            stage("cordon_village_load_requested",cycle);
            return;
        }
        village_profile_complete(actor);
    }

    void village_profile_frame(CLevel* level, CActor* actor, u64 now)
    {
        if (actor && !actor->g_Alive()) {
            record("XCEL_VILLAGE_FAILURE reason=actor_died\n");
            valid_frames = false;
            stop(actor);
            return;
        }
        if (!valid_actor(level,actor) || Device.dwPrecacheFrame) return;
        if (bool(ai().get_alife()) == fog_no_alife || xr_strcmp(*level->name(),"l01_escape")) {
            record("XCEL_VILLAGE_FAILURE reason=session\n");
            valid_frames = false;
            stop(actor);
            return;
        }
        if (!GodMode()) psActorFlags.set(AF_GODMODE,TRUE);
        VillageProfile& v = village_profile;
        const float heading = .2f;
        const u64 world = ai().get_alife() ? ai().alife().time_manager().game_time() : 0;
        if (v.restore_tick) {
            const bool loaded = InterlockedCompareExchange(&cordon_restore_done,0,0) != 0;
            if (!loaded && now-v.restore_tick < u64(frequency.QuadPart)*120) return;
            const float drift = actor->Position().distance_to(v.checkpoint);
            const bool restored = loaded && drift <= .25f;
            record("XCEL_VILLAGE_RESTORE loaded=%u ok=%u drift_m=%.3f\n",unsigned(loaded),unsigned(restored),drift);
            valid_frames = valid_frames && restored;
            village_profile_complete(actor);
            return;
        }
        if (v.phase == 2) {
            village_profile_finish(actor,now);
            return;
        }
        if (!running) {
            running = level_actor_ready = player_ready = true;
            first_counts = xr_session_observe_xbox::snapshot();
            v.timed = !fog_no_alife && fog_flag("game:\\cordon_cell_world_time_profile.flag");
            v.fps_limit = v.timed && fog_flag("game:\\cordon_cell_profile_20fps.flag") ? 20u : 0u;
            record("XCEL_VILLAGE_PACING limit=%u\n",v.fps_limit);
            v.world_ready = world;
            v.anchor.set(-208.864456f,-20.168003f,-143.759323f);
            teleport(*actor,v.anchor,heading);
            v.admission_probe = fog_flag("game:\\cordon_alife_admission_probe.flag");
            v.fixed_eye = fog_flag("game:\\cordon_cell_fixed_eye.flag");
            if (v.fixed_eye) {
                v.eye = v.anchor;
                v.eye.y += 1.55f;
                level->Cameras().AddCamEffector(xr_new<VillageFixedEye>(v.eye));
                record("XCEL_VILLAGE_FIXED_EYE x=%.6f y=%.6f z=%.6f\n",v.eye.x,v.eye.y,v.eye.z);
            }
            record("XCEL_VILLAGE_READY alife=%u x=%.6f y=%.6f z=%.6f\n",
                unsigned(!fog_no_alife),v.anchor.x,v.anchor.y,v.anchor.z);
            record("XCEL_VILLAGE_INPUTS timed=%u script_crc=%08x bootstrap_crc=%08x\n",
                unsigned(v.timed),village_input_crc("$game_scripts$","smart_terrain.script"),
                village_input_crc("$app_data_root$","bootstrap.ltx"));
            stage("cordon_village_profile_ready",cycle);
            return;
        }
        if (v.warmup < village_warmup_frames || (v.timed && world-v.world_ready < village_world_warmup_ms)) {
            if (++v.warmup >= village_max_samples) {
                record("XCEL_VILLAGE_FAILURE reason=world_warmup_timeout\n");
                valid_frames = false;
                stop(actor);
            }
            return;
        }
        const char* label = v.phase ? "turn" : "still";
        MEMORYSTATUS memory = {sizeof(memory)};
        GlobalMemoryStatus(&memory);
        u32 cells[6];
        xr_cell_read_stats(cells);
        if (!v.tick) {
            v.frame_sleeps = 0;
            v.minimum = memory.dwAvailPhys;
            v.reads = cells[1];
            v.draws = cells[4];
            v.view = Device.vCameraDirection;
            v.half_turn = false;
            v.saw_half = false;
            v.max_drift = v.max_eye_drift = 0.f;
            v.world_start = world;
            v.server_objects = ai().get_alife() ? ai().alife().objects().objects().size() : 0;
            v.client_objects = level->Objects.o_count();
            if (v.admission_probe)
                valid_frames = admission_probe_window(label,true) && valid_frames;
            start_route_log_window();
            LARGE_INTEGER start;
            QueryPerformanceCounter(&start);
            v.tick = start.QuadPart;
            spatial_frame_profile.begin(v.tick);
            return;
        }
        if (now <= v.tick) return;
        if (v.fps_limit) {
            const u64 hz = frequency.QuadPart;
            const u64 frame_target = hz / v.fps_limit;
            const u64 elapsed = now - v.tick;
            if (elapsed < frame_target) {
                Sleep(DWORD(((frame_target - elapsed) * 1000 + hz - 1) / hz));
                LARGE_INTEGER paced;
                QueryPerformanceCounter(&paced);
                now = paced.QuadPart;
                ++v.frame_sleeps;
            }
        }
        const u64 interval = now - v.tick;
        v.tick = now;
        static u64 intervals[village_max_samples];
        intervals[v.frames++] = interval;
        v.minimum = _min(v.minimum,u32(memory.dwAvailPhys));
        v.max_drift = _max(v.max_drift,actor->Position().distance_to_sqr(v.anchor));
        if (v.fixed_eye) v.max_eye_drift = _max(v.max_eye_drift,Device.vCameraPosition.distance_to_sqr(v.eye));
        spatial_frame_profile.add(now,interval);
        const u64 world_elapsed = world-v.world_start;
        const float progress = v.timed ? float(world_elapsed)/village_world_sample_ms : float(v.frames)/village_sample_frames;
        if (v.phase && !v.saw_half && progress >= .5f) {
            v.saw_half = true;
            v.half_turn = v.view.dotproduct(Device.vCameraDirection) < -.95f;
        }
        ++completed;
        if (progress < 1.f && v.frames < village_max_samples) {
            if (v.phase) actor->cam_Active()->Set(heading+2.f*PI*progress,0.f,0.f);
            return;
        }
        const RouteLogCosts log_cost = end_route_log_window();
        spatial_frame_profile.end(label,v.phase,frequency.QuadPart);
        record("XCEL_VILLAGE_PACING_WINDOW phase=%s limit=%u sleeps=%u\n",label,v.fps_limit,v.frame_sleeps);
        if (v.admission_probe)
            valid_frames = admission_probe_window(label,false) && valid_frames;
        u64 total = 0;
        u32 over33 = 0, over50 = 0, over100 = 0;
        const u64 hz = frequency.QuadPart;
        for (u32 i = 0; i < v.frames; ++i) {
            const u64 ticks = intervals[i];
            total += ticks;
            over33 += ticks*30 > hz;
            over50 += ticks*20 > hz;
            over100 += ticks*10 > hz;
        }
        std::sort(intervals,intervals+v.frames);
        const double ms = 1000./double(hz);
        const bool view_ok = v.phase ? v.half_turn && v.view.dotproduct(Device.vCameraDirection) > .95f :
            v.view.dotproduct(Device.vCameraDirection) > .99f;
        const bool covered = v.timed ? world_elapsed >= village_world_sample_ms && v.frames >= 100 : v.frames == village_sample_frames;
        const bool position_ok = v.fixed_eye ? v.max_eye_drift <= .02f*.02f : v.max_drift < 4.f;
        if (v.fixed_eye)
            record("XCEL_VILLAGE_EYE phase=%s ok=%u max_drift_m=%.4f\n",
                label,unsigned(position_ok),_sqrt(v.max_eye_drift));
        const bool ok = covered && v.minimum && position_ok && view_ok && cells[4] > v.draws && !log_cost.writes;
        record("XCEL_VILLAGE_WORLD phase=%s start_ms=%I64u end_ms=%I64u elapsed_ms=%I64u covered=%u\n",
            label,v.world_start,world,world_elapsed,unsigned(covered));
        record("XCEL_VILLAGE_POPULATION phase=%s server_start=%u server_end=%u client_start=%u client_end=%u\n",
            label,v.server_objects,ai().get_alife() ? u32(ai().alife().objects().objects().size()) : 0,
            v.client_objects,u32(level->Objects.o_count()));
        record("XCEL_VILLAGE_WINDOW phase=%s ok=%u frames=%u fps=%.3f p50_ms=%.3f p95_ms=%.3f p99_ms=%.3f max_ms=%.3f over33=%u over50=%u over100=%u min_free_bytes=%u xcel_reads=%u xcel_draws=%u max_drift_m=%.3f log_writes=%u\n",
            label,unsigned(ok),v.frames,double(hz)*v.frames/double(total),
            ms*intervals[(50*v.frames+99)/100-1],ms*intervals[(95*v.frames+99)/100-1],
            ms*intervals[(99*v.frames+99)/100-1],ms*intervals[v.frames-1],over33,over50,over100,
            v.minimum,cells[1]-v.reads,cells[4]-v.draws,_sqrt(v.max_drift),log_cost.writes);
        valid_frames = valid_frames && ok;
        v.tick = 0;
        v.frames = 0;
        if (++v.phase != 2) return;
        if (v.fixed_eye)
            level->Cameras().RemoveCamEffector(cefDemo);
        village_profile_finish(actor,now);
    }
