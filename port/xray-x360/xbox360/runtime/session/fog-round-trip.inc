    enum {
        round_trip_road_points = sizeof(round_trip_points) / sizeof(round_trip_points[0]),
        round_trip_arrival_frames = 40,
        round_trip_sweep_frames = 56,
        round_trip_frames = round_trip_arrival_frames + 2*round_trip_sweep_frames,
        round_trip_captures = 6
    };

    struct RoundTrip {
        u32 sequence, frame, placed_frame, minimum;
        bool turned;
        float heading;
        Fvector anchor, direction;
        u64 tick, io[4], prepared[8], times[round_trip_sweep_frames];

        RoundTrip() : sequence(0), frame(0), placed_frame(0), turned(false) {}
    } round_trip;

    unsigned round_trip_road_count() const
    {
        return npp_round_trip ? sizeof(npp_round_trip_points) / sizeof(npp_round_trip_points[0]) : round_trip_road_points;
    }

    unsigned round_trip_visit_count() const
    {
        return 2 * round_trip_road_count();
    }

    int round_trip_point(unsigned sequence) const
    {
        if (!sequence)
            return -1;
        return sequence <= round_trip_road_count() ? int(sequence) - 1 : round_trip_visit_count() - 1 - sequence;
    }

    void round_trip_begin_phase()
    {
        round_trip.minimum = u32(-1);
        geometry_io_sample(round_trip.io);
        xr_prepared_geometry_sample(round_trip.prepared);
        LARGE_INTEGER begin;
        QueryPerformanceCounter(&begin);
        round_trip.tick = begin.QuadPart;
    }

    void round_trip_place(CActor& actor)
    {
        const unsigned visit = round_trip.sequence;
        const int point = round_trip_point(visit);
        Fvector& anchor = round_trip.anchor;
        round_trip.heading = .2f;
        if (point < 0) {
            // Explicit supported ground avoids measuring a fall at the default spawn.
            if (npp_round_trip)
                anchor.set(-82.f, .379724f, 70.f);
            else
                anchor.set(-201.5f, -19.92f, -147.5f);
            stage("cordon_round_trip_village", cycle);
        } else {
            const float (*points)[3] = npp_round_trip ? npp_round_trip_points : round_trip_points;
            const float* position = points[point];
            anchor.set(position[0], position[1], position[2]);
            const unsigned before = point == round_trip_road_count()-1 ? point-1 : point;
            const float* a = points[before];
            const float* b = points[before+1];
            // Use the same absolute view at each matched outbound/return stop.
            round_trip.heading = atan2f(b[0]-a[0], a[2]-b[2]);
            if (visit == 1) stage("cordon_round_trip_south", cycle);
            if (visit == round_trip_road_count()) stage("cordon_round_trip_north", cycle);
        }
        record("CORDON_RT_PLACE seq=%u point=%d leg=%s x=%.3f y=%.3f z=%.3f\n",
            visit, point, !visit ? "village" : visit <= round_trip_road_count() ? "out" : "back",
            anchor.x, anchor.y, anchor.z);
        round_trip.frame = 0;
        round_trip.turned = false;
        round_trip.placed_frame = Device.dwFrame;
        first_counts = xr_session_observe_xbox::snapshot();
        round_trip_begin_phase();
        teleport(actor, anchor, round_trip.heading);
    }

    void round_trip_report(const char* phase, unsigned count)
    {
        u64 io[4], prepared[8];
        geometry_io_sample(io);
        xr_prepared_geometry_sample(prepared);
        u64* times = round_trip.times;
        std::sort(times, times+count);
        unsigned over100 = 0;
        for (unsigned i = 0; i < count; ++i)
            over100 += times[i]*10 > u64(frequency.QuadPart);
        record("CORDON_RT_PHASE seq=%u phase=%s frames=%u hz=%I64d p50=%I64u p95=%I64u worst=%I64u over100=%u min_free=%u reads=%I64u bytes=%I64u io=%I64u "
            "cache_reads=%I64u cache_bytes=%I64u cache_io=%I64u cache_served=%I64u "
            "batch_reads=%I64u batch_bytes=%I64u batch_used=%I64u history_hits=%I64u\n",
            round_trip.sequence, phase, count, frequency.QuadPart, times[(count-1)/2],
            times[(95*count+99)/100-1], times[count-1], over100, round_trip.minimum,
            io[0]-round_trip.io[0], io[1]-round_trip.io[1], io[2]-round_trip.io[2],
            prepared[0]-round_trip.prepared[0], prepared[1]-round_trip.prepared[1],
            prepared[2]-round_trip.prepared[2], prepared[3]-round_trip.prepared[3],
            prepared[4]-round_trip.prepared[4], prepared[5]-round_trip.prepared[5],
            prepared[6]-round_trip.prepared[6], prepared[7]-round_trip.prepared[7]);
    }

    void fog_round_trip_frame(CLevel* level, CActor* actor, u64 now)
    {
        if (Device.dwPrecacheFrame)
            return;
        if (!valid_actor(level, actor) || ai().get_alife() || xr_strcmp(*level->name(), npp_round_trip ? "l12_stancia_2" : "l01_escape")) {
            if (running && Device.dwFrame-round_trip.placed_frame > round_trip_frames+120) {
                record("CORDON_RT_FAILURE seq=%u reason=actor_or_level\n",round_trip.sequence);
                valid_frames = false;
                stop(actor);
            }
            return;
        }
        if (!running) {
            const SpatialLevelProfile* profile = xr_spatial_level_profile();
            if (!profile) {
                record("CORDON_RT_FAILURE seq=0 reason=requires_spatial_profile\n");
                valid_frames = false;
                stop(actor);
                return;
            }
            running = level_actor_ready = player_ready = true;
            round_trip_place(*actor);
            return;
        }
        if (now <= round_trip.tick)
            return;
        const unsigned frame = round_trip.frame++;
        ++completed;
        round_trip.times[frame < round_trip_arrival_frames ? frame : (frame-round_trip_arrival_frames)%round_trip_sweep_frames] = now-round_trip.tick;
        round_trip.tick = now;
        MEMORYSTATUS memory = {sizeof(memory)};
        GlobalMemoryStatus(&memory);
        round_trip.minimum = _min(round_trip.minimum, u32(memory.dwAvailPhys));
        const Fvector& position = actor->Position();
        if (round_trip.frame == round_trip_arrival_frames) {
            round_trip_report("arrival", round_trip_arrival_frames);
            xr_cordon_spatial_cover(position.x, position.z, round_trip.sequence*3);
            round_trip.direction = Device.vCameraDirection;
            round_trip_begin_phase();
            actor->cam_Active()->Set(round_trip.heading + 2.f*PI/round_trip_sweep_frames, 0.f, 0.f);
            return;
        }
        if (round_trip.frame < round_trip_arrival_frames)
            return;
        const unsigned sweep = round_trip.frame - round_trip_arrival_frames;
        const unsigned step = (sweep - 1) % round_trip_sweep_frames + 1;
        if (sweep == round_trip_sweep_frames/2)
            round_trip.turned = round_trip.direction.dotproduct(Device.vCameraDirection) < -.95f;
        if (sweep == round_trip_sweep_frames) {
            round_trip_report("sweep", round_trip_sweep_frames);
            xr_cordon_spatial_cover(position.x, position.z, round_trip.sequence*3+1);
            round_trip_begin_phase();
        }
        if (sweep < 2*round_trip_sweep_frames) {
            actor->cam_Active()->Set(round_trip.heading + 2.f*PI*float(step%round_trip_sweep_frames+1)/round_trip_sweep_frames, 0.f, 0.f);
            return;
        }

        round_trip_report("resweep", round_trip_sweep_frames);
        xr_cordon_spatial_cover(position.x, position.z, round_trip.sequence*3+2);
        last_counts = xr_session_observe_xbox::snapshot();
        const bool position_ok = position.distance_to_sqr(round_trip.anchor) < 4.f;
        const bool updates = last_counts.values[0]-first_counts.values[0] >= round_trip_frames-1;
        const CEnvDescriptorMixer& env = g_pGamePersistent->Environment().CurrentEnv;
        float near_distance = env.fog_near, far_distance = env.fog_far;
        xr_spatial_fog_range(near_distance, far_distance);
        const unsigned visit = round_trip.sequence;
        record("CORDON_RT_REACHED seq=%u point=%d x=%.3f y=%.3f z=%.3f fog_end=%.3f rain=%.4f position=%u turn=%u updates=%u\n",
            visit, round_trip_point(visit), position.x, position.y, position.z, far_distance,
            env.rain_density,
            unsigned(position_ok), unsigned(round_trip.turned), unsigned(updates));
        const unsigned midpoint = (round_trip_road_count()-1)/2;
        if (!visit || visit==1 || visit==midpoint+1 || visit==round_trip_road_count() ||
            visit==round_trip_visit_count()-1-midpoint || visit==round_trip_visit_count()-1) {
            if (capture(400+visit)) ++capture_count;
            else captures_ok = false;
        }
        valid_frames = valid_frames && position_ok && round_trip.turned && updates && captures_ok;
        ++finished_visits;
        if (!valid_frames || ++round_trip.sequence == round_trip_visit_count()) {
            record("CORDON_RT_DONE stops=%u road_points=%u captures=%u ok=%u\n",
                finished_visits, round_trip_road_count(), capture_count, unsigned(valid_frames));
            stage("cordon_round_trip_finished", cycle);
            stop(actor);
        } else {
            round_trip_place(*actor);
        }
    }
