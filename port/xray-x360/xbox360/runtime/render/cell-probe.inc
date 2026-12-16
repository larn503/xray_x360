    u32 cell_frame, cell_reads, cell_updates, cell_minimum;
    bool cell_flying;
    Fvector cell_ground_camera;

    enum { cell_hold_frames = 120, cell_stop_frames = 25,
        cell_road_legs = (round_trip_road_points - 1) / 2,
        cell_road_frames = cell_road_legs * cell_stop_frames };
    struct CellTiming {
        u32 phase, count, minimum, reads, draws;
        u64 previous, samples[cell_road_frames];
        CellTiming() : phase(0), count(0), previous(0) {}
    } cell_timing;

    void cell_road_place(CActor& actor, u32 point, float heading)
    {
        Fvector position;
        position.set(round_trip_points[point][0],round_trip_points[point][1],round_trip_points[point][2]);
        teleport(actor,position,heading);
    }

    void cell_performance_frame(CActor& actor, const u32* stats, u32 available)
    {
        CellTiming& t = cell_timing;
        const char* labels[] = {"still","turn","outbound","return"};
        const u32 limit = t.phase < 2 ? cell_hold_frames : cell_road_frames;
        LARGE_INTEGER now;
        if (!t.count) {
            start_route_log_window();
            t.minimum = available;
            t.reads = stats[1];
            t.draws = stats[4];
            QueryPerformanceCounter(&now);
            t.previous = now.QuadPart;
        } else {
            QueryPerformanceCounter(&now);
            t.samples[t.count-1] = u64(now.QuadPart)-t.previous;
            t.previous = now.QuadPart;
            t.minimum = _min(t.minimum,available);
        }
        if (t.count == limit) {
            const RouteLogCosts log_cost = end_route_log_window();
            u64 total = 0;
            u32 over33 = 0, over50 = 0, over100 = 0;
            const u64 hz = frequency.QuadPart;
            for (u32 i = 0; i < limit; ++i) {
                const u64 ticks = t.samples[i];
                total += ticks;
                if (ticks * 30 > hz) ++over33;
                if (ticks * 20 > hz) ++over50;
                if (ticks * 10 > hz) ++over100;
            }
            std::sort(t.samples,t.samples+limit);
            const double ms = 1000. / double(hz);
            const u32 reads = stats[1]-t.reads, draws = stats[4]-t.draws;
            const bool ok = t.samples[0] && t.minimum && draws && !log_cost.writes && (t.phase >= 2 || !reads);
            record("XCEL_PERF phase=%s ok=%u frames=%u fps=%.3f mean_ms=%.3f p50_ms=%.3f p95_ms=%.3f p99_ms=%.3f max_ms=%.3f over33=%u over50=%u over100=%u reads=%u draws=%u min_free_bytes=%u log_writes=%u\n",
                labels[t.phase],unsigned(ok),limit,total ? double(hz)*limit/double(total) : 0.,double(total)*ms/limit,
                double(t.samples[(limit+1)/2-1])*ms,double(t.samples[(limit*95+99)/100-1])*ms,
                double(t.samples[(limit*99+99)/100-1])*ms,double(t.samples[limit-1])*ms,
                over33,over50,over100,reads,draws,t.minimum,log_cost.writes);
            valid_frames = valid_frames && ok;
            t.count = 0;
            if (++t.phase == 4) {
                record("XCEL_PERF_COMPLETE phases=4 ok=%u\n",unsigned(valid_frames));
                finished_visits = 1;
                stop(&actor);
            }
            return;
        }
        if (t.phase == 1)
            actor.cam_Active()->Set(2.f*PI*float(t.count)/limit,0.f,0.f);
        if (t.phase >= 2 && t.count % cell_stop_frames == 0) {
            const u32 leg = t.count/cell_stop_frames;
            const u32 point = t.phase == 2 ? (leg+1)*2 : (cell_road_legs-1-leg)*2;
            cell_road_place(actor,point,t.phase == 2 ? 0.f : PI);
        }
        ++t.count;
    }

    void cell_camera(CLevel& level, bool fly, bool automated)
    {
        xr_cell_freeze(fly);
        if (fly) level.Cameras().AddCamEffector(xr_new<CellCamera>(automated));
        else level.Cameras().RemoveCamEffector(cefDemo);
        cell_flying = fly;
    }

    void cell_frame_step(CLevel* level, CActor* actor)
    {
        if (!valid_actor(level,actor) || Device.dwPrecacheFrame) return;
        if (!running) {
            running = player_ready = level_actor_ready = true;
            first_counts = xr_session_observe_xbox::snapshot();
            cell_minimum = u32(-1);
            float near_fog = 0.f, end_fog = 0.f;
            xr_spatial_fog_range(near_fog,end_fog);
            record("XCEL_ACTOR_READY manual=%u fog_near=%.3f fog_end=%.3f\n",unsigned(cell_manual),near_fog,end_fog);
        }
        ++completed;
        last_counts = xr_session_observe_xbox::snapshot();
        if (!GodMode()) psActorFlags.set(AF_GODMODE,TRUE);
        if (cell_manual) {
            finished_visits = 1;
            if (xr_input_take_preview_next_xbox()) cell_camera(*level,!cell_flying,false);
            return;
        }

        u32 stats[6];
        xr_cell_read_stats(stats);
        MEMORYSTATUS memory = {sizeof(memory)};
        GlobalMemoryStatus(&memory);
        cell_minimum = _min(cell_minimum,u32(memory.dwAvailPhys));
        const u32 frame = ++cell_frame;
        if (frame == 3) {
            // These anchors use the existing Cordon CFORM and AI validation.
            Fvector p;
            p.set(round_trip_points[7][0],round_trip_points[7][1],round_trip_points[7][2]);
            teleport(*actor,p,0.f);
        }
        if (cell_fade_probe && (frame == 5 || frame == 13 || frame == 22)) {
            const u32 image = frame == 5 ? 510 : frame == 13 ? 511 : 512;
            u32 fade[5];
            xr_cell_read_fade(fade);
            record("XCEL_FADE_PROBE frame=%u applied=%u unsupported=%u appear=%u distance=%u disappear=%u\n",
                frame,fade[0],fade[1],fade[2],fade[3],fade[4]);
            if (capture(image)) ++capture_count; else captures_ok = false;
        }
        if (frame == 23) {
            cell_reads = stats[1]; cell_updates = stats[0];
            if (capture(501)) ++capture_count; else captures_ok = false;
        }
        if (frame >= 24 && frame < 54)
            actor->cam_Active()->Set(2.f*PI*float(frame-23)/30.f,0.f,0.f);
        if (frame == 54) {
            const bool same = stats[1] == cell_reads && stats[0] == cell_updates;
            record("XCEL_TURN unchanged=%u before=%u after=%u\n",unsigned(same),cell_reads,stats[1]);
            valid_frames = valid_frames && same && stats[4];
            Fvector p;
            p.set(round_trip_points[10][0],round_trip_points[10][1],round_trip_points[10][2]);
            teleport(*actor,p,PI);
        }
        if (frame == 80) {
            valid_frames = valid_frames && stats[0] > cell_updates && stats[1] > cell_reads;
            cell_reads = stats[1]; cell_updates = stats[0];
            cell_ground_camera = Device.vCameraPosition;
            cell_camera(*level,true,true);
        }
        if (frame == 126) {
            const float delta = Device.vCameraPosition.distance_to(cell_ground_camera);
            const bool same = stats[1] == cell_reads && stats[0] == cell_updates;
            record("XCEL_FLIGHT unchanged=%u green=%u before=%u after=%u distance=%.3f\n",
                unsigned(same),stats[5],cell_reads,stats[1],delta);
            valid_frames = valid_frames && same && delta > 55.f && (cell_profile_fog ? !stats[5] : stats[5] > 0);
            if (capture(502)) ++capture_count; else captures_ok = false;
            cell_camera(*level,false,true);
        }
        if (frame == 141) {
            const float distance = Device.vCameraPosition.distance_to(actor->Position());
            record("XCEL_RETURN distance=%.3f\n",distance);
            valid_frames = valid_frames && distance < 4.f;
        }
        const unsigned anchors[] = {15,20,25,19,13,8,3,8};
        if (frame >= 150 && (frame-150)%18 == 0 && (frame-150)/18 < sizeof(anchors)/sizeof(anchors[0])) {
            const unsigned p = anchors[(frame-150)/18];
            Fvector position;
            position.set(round_trip_points[p][0],round_trip_points[p][1],round_trip_points[p][2]);
            teleport(*actor,position,PI);
        }
        if (frame == 310) {
            if (capture(503)) ++capture_count; else captures_ok = false;
            valid_frames = valid_frames && stats[2] && stats[3] && captures_ok;
            record("XCEL_AUTO complete=%u updates=%u reads=%u evicted=%u reused=%u active_draws=%u green_draws=%u minimum_available=%u captures=%u\n",
                unsigned(valid_frames),stats[0],stats[1],stats[2],stats[3],stats[4],stats[5],cell_minimum,capture_count);
            u32 fade[5];
            xr_cell_read_fade(fade);
            record("XCEL_FADE_RESULT applied=%u unsupported=%u appear=%u distance=%u disappear=%u\n",
                fade[0],fade[1],fade[2],fade[3],fade[4]);
            cell_road_place(*actor,0,0.f);
        }
        if (frame > 370) cell_performance_frame(*actor,stats,memory.dwAvailPhys);
    }
