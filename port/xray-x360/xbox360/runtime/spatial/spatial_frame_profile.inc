    struct SpatialFrameProfile {
        struct Schedule {
            alife_schedule_trace::Frame objects;
            respawn_spawn_trace::Frame spawn;
            alife_brain_trace::Frame brains;
            u32 frame;
        };
#include "../session/village-brain-profile.inc"
#include "../session/village-brain-phases.inc"
        u32 schedule_calls, schedule_frames, schedule_limit, schedule_sweeps;
        Schedule longest_schedule;
        respawn_spawn_trace::Frame spawn_window;
        enum { PhaseCount = 9, PassCount = 18, DynamicCount = 11, SlowCount = 8 };
        struct Sample {
            u64 phase[PhaseCount], pass[PassCount], dynamic[DynamicCount];
            u64 cpu[cordon_cpu::Count], io[4], shadows[spatial_shadow::Count];
            u64 stream[spatial_stream::Count];
            u64 detail[5], opaque[9], detail_lod, hom[2], texture[dds_timing::Fields];
            u64 queue_parts[r1_queue_breakdown::Fields];
            Fvector camera;
        };
        struct Frame {
            u64 time;
            u32 number;
            Sample delta;
            alife_work::Frame work;
            client_update_trace::Frame client;
        };

        Sample previous, start;
        Frame longest_detail, longest_opaque, longest_texture, longest_bind;
        Frame slow[SlowCount], longest_client;
        u64 client_calls, client_ticks;
        bool trace_client, trace_scheduler;
        Frame longest_engine_scheduler, longest_engine_update;
        u32 frames, balanced, online, offline, admission_start[2];
        u64 switching, scheduled;
        u32 slices_begin[13], deferred_begin[9];
        asset_spawn_detail::Read archive_dds_begin;
        r1_dds_ahead::Stats dds_ahead_begin;
        u64 compact_tail_start[compact_tail::Count];
        LevelGcSliceStats lua_slice_start;
        UserdataSpanStats userdata_span_start;
        cell_visual_lookup::Stats visual_lookup_start;
        cell_shader_pair::Stats shader_start;

        static void read(Sample& sample, u64 now)
        {
            xr_sample_frame_phases(now, sample.phase);
            xr_r1_pass_totals(sample.pass);
            xr_cordon_dynamic_profile(sample.dynamic);
            xr_cordon_cpu_profile_sample(sample.cpu);
            geometry_io_sample(sample.io);
            xr_spatial_shadow_sample(sample.shadows);
            xr_spatial_stream_sample(sample.stream);
            xr_r1_detail_cost_snapshot(sample.detail);
            xr_r1_opaque_cost(sample.opaque);
            dds_timing::snapshot_dds(sample.texture);
            r1_queue_breakdown::xr_r1_queue_snapshot(sample.queue_parts);
            xr_r1_hom_cost(sample.hom);
            sample.detail_lod = xr_r1_detail_lod_ticks();
            sample.camera = Device.vCameraDirection;
        }

        void begin(u64 now)
        {
            ZeroMemory(this, sizeof(*this));
            trace_client = fog_flag("game:\\cordon_client_update_trace.flag");
            xr_client_update_measure(trace_client);
            trace_scheduler = fog_flag("game:\\cordon_scheduler_frame_trace.flag");
            if (trace_scheduler) {
                LARGE_INTEGER frequency;
                QueryPerformanceFrequency(&frequency);
                scheduler_frame::begin();
                scheduler_detail::beginWindow();
                scheduler_dwell::begin(frequency.QuadPart);
            }
            xr_alife_measure_enable(true);
            xr_r1_opaque_measure(true);
            xr_r1_static_hom_cost(static_hom_start);
            r1_batch_lookup::xr_r1_batch_reset();
            primary_bone_key_profile::xr_primary_bone_key_measure(fog_flag("game:\\cordon_trace_primary_bone_key.flag"));
            r1_queue_breakdown::xr_r1_queue_measure(fog_flag("game:\\cordon_r1_queue_breakdown.flag"));
            xr_bind_spike_reset();
            xr_zone_admission_dispatch(admission_start);
            xr_archive_dds_detail(&archive_dds_begin);
            xr_dds_ahead_stats(&dds_ahead_begin);
            xr_compact_tail_snapshot(compact_tail_start);
            xr_lua_gc_slice_snapshot(&lua_slice_start);
            xr_userdata_span_snapshot(&userdata_span_start);
            xr_cell_visual_lookup_snapshot(visual_lookup_start);
            xr_cell_shader_snapshot(shader_start);
            level_gc_profile::begin(fog_flag("game:\\cordon_level_gc_profile.flag"));
            dds_timing::measure_dds(true);
            dds_fallback_trace::begin(fog_flag("game:\\cordon_dds_fallback_trace.flag"));
            xr_respawn_spawn_trace_enable(true);
            Schedule discarded;
            alife_brain_trace::Phases discarded_phases;
            xr_alife_phase_trace_take(&discarded_phases);
            xr_alife_schedule_trace_take(&discarded.objects);
            xr_alife_brain_trace_take(&discarded.brains);
            xr_respawn_spawn_trace_take(&discarded.spawn);
            xr_alife_drain_reset();
            xr_alife_slice_stats(slices_begin);
            xr_alife_deferred_tick_stats(deferred_begin);
            read(start, now);
            previous = start;
        }

        template <size_t N>
        static void subtract(u64 (&out)[N], const u64 (&end)[N], const u64 (&begin)[N])
        {
            for (unsigned i = 0; i < N; ++i)
                out[i] = end[i] - begin[i];
        }

        static void delta(Sample& out, const Sample& end, const Sample& begin)
        {
            subtract(out.phase, end.phase, begin.phase);
            subtract(out.pass, end.pass, begin.pass);
            subtract(out.dynamic, end.dynamic, begin.dynamic);
            subtract(out.cpu, end.cpu, begin.cpu);
            subtract(out.io, end.io, begin.io);
            subtract(out.shadows, end.shadows, begin.shadows);
            subtract(out.stream, end.stream, begin.stream);
            subtract(out.detail, end.detail, begin.detail);
            subtract(out.opaque, end.opaque, begin.opaque);
            subtract(out.texture,end.texture,begin.texture);
            subtract(out.queue_parts,end.queue_parts,begin.queue_parts);
            subtract(out.hom, end.hom, begin.hom);
            out.detail_lod = end.detail_lod-begin.detail_lod;
            out.camera = end.camera;
        }

        void add(u64 now, u64 interval)
        {
            Sample current;
            read(current, now);
            Frame frame;
            frame.time = interval;
            frame.number = Device.dwFrame;
            delta(frame.delta, current, previous);
            xr_alife_measure_take(&frame.work);
            ZeroMemory(&frame.client, sizeof(frame.client));
            if (trace_client) {
                xr_client_update_take(frame.client);
                client_calls += frame.client.calls;
                const u64 ticks = frame.client.update_ticks + frame.client.release_ticks + frame.client.destroy_ticks;
                client_ticks += ticks;
                if (ticks > longest_client.client.update_ticks + longest_client.client.release_ticks + longest_client.client.destroy_ticks)
                    longest_client = frame;
            }
            Schedule schedule;
            schedule.frame = frame.number;
            xr_alife_schedule_trace_take(&schedule.objects);
            xr_alife_brain_trace_take(&schedule.brains);
            brain_profile.add(schedule.brains,schedule.frame);
            add_brain_phases();
            xr_respawn_spawn_trace_take(&schedule.spawn);
            for (unsigned i = 0; i < respawn_spawn_trace::Count; ++i) {
                spawn_window.phase[i].calls += schedule.spawn.phase[i].calls;
                spawn_window.phase[i].ticks += schedule.spawn.phase[i].ticks;
            }
            schedule_calls += schedule.objects.calls;
            schedule_frames += schedule.objects.calls != 0;
            if (frame.work.sweeps) {
                schedule_sweeps += frame.work.sweeps;
                schedule_limit = frame.work.scheduled_limit;
            }
            if (schedule.objects.longest.elapsed > longest_schedule.objects.longest.elapsed)
                longest_schedule = schedule;
            ++frames;
            online += frame.work.online;
            offline += frame.work.offline;
            switching += frame.work.switching;
            scheduled += frame.work.scheduled;
            u64 phase_ticks = 0;
            for (unsigned i = 0; i < PhaseCount; ++i)
                phase_ticks += frame.delta.phase[i];
            balanced += phase_ticks == interval;
            previous = current;
            if (frame.delta.texture[dds_timing::FirstBind*3] >
                longest_texture.delta.texture[dds_timing::FirstBind*3])
                longest_texture = frame;
            if (frame.delta.texture[dds_timing::DeviceBind*3] >
                longest_bind.delta.texture[dds_timing::DeviceBind*3])
                longest_bind = frame;
            if (trace_scheduler) {
                if (frame.delta.cpu[cordon_cpu::SchedulerTotal] > longest_engine_scheduler.delta.cpu[cordon_cpu::SchedulerTotal])
                    longest_engine_scheduler = frame;
                if (frame.delta.phase[1] > longest_engine_update.delta.phase[1])
                    longest_engine_update = frame;
            }
            const unsigned opaque_pass = 8;
            if (frame.delta.pass[opaque_pass] > longest_opaque.delta.pass[opaque_pass])
                longest_opaque = frame;
            const unsigned details_pass = 9;
            if (frame.delta.pass[details_pass] > longest_detail.delta.pass[details_pass])
                longest_detail = frame;
            if (interval <= slow[SlowCount - 1].time)
                return;
            unsigned slot = SlowCount - 1;
            while (slot && interval > slow[slot - 1].time) {
                slow[slot] = slow[slot - 1];
                --slot;
            }
            slow[slot] = frame;
        }

        static void client_fields(const char* kind, const char* selection, const Frame& frame)
        {
            const client_update_trace::Frame& c = frame.client;
            record("XCEL_VILLAGE_CLIENT phase=%s sample=%s frame=%u frame_ticks=%I64u objects=%I64u calls=%u update=%I64u release=%I64u destroy=%I64u removed=%u single=%I64u id=%u section=%s\n",
                kind, selection, frame.number, frame.time, frame.delta.cpu[cordon_cpu::Objects], c.calls,
                c.update_ticks, c.release_ticks, c.destroy_ticks, c.destroy_count,
                c.longest_ticks, unsigned(c.object_id), c.section[0] ? c.section : "-");
            if (c.stalker[stalker_client_trace::BeforeBase])
                record("XCEL_VILLAGE_STALKER phase=%s sample=%s frame=%u id=%u pre_base=%I64u inherited=%I64u physics=%I64u sight=%I64u step=%I64u weapon=%I64u\n",
                    kind, selection, frame.number, unsigned(c.object_id),
                    c.stalker[0], c.stalker[1], c.stalker[2], c.stalker[3], c.stalker[4], c.stalker[5]);
            using namespace stalker_client_trace;
            if (c.stalker[MonsterSetup] || c.stalker[MonsterBase])
                record("XCEL_VILLAGE_MONSTER phase=%s sample=%s frame=%u id=%u setup=%I64u base=%I64u callbacks=%I64u sound=%I64u net=%I64u movement=%I64u transform=%I64u controller=%I64u\n",
                    kind, selection, frame.number, unsigned(c.object_id), c.stalker[MonsterSetup], c.stalker[MonsterBase],
                    c.stalker[MonsterCallbacks], c.stalker[MonsterSound], c.stalker[MonsterNetwork],
                    c.stalker[MonsterMovement], c.stalker[MonsterTransform], c.stalker[MonsterController]);
        }

#include "../session/scheduler-frame-log.inc"

        static void fields(const Sample& sample)
        {
            const u64* p = sample.phase;
            const u64* cpu = sample.cpu;
            const u64* d = sample.dynamic;
            record(" outside=%I64u update=%I64u dispatch=%I64u begin=%I64u render=%I64u end=%I64u present=%I64u join=%I64u fallback=%I64u",
                p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8]);
            record(" level=%I64u objects=%I64u script=%I64u scheduler=%I64u net=%I64u server=%I64u lua_gc=%I64u",
                cpu[cordon_cpu::LevelTotal], cpu[cordon_cpu::Objects], cpu[cordon_cpu::Script],
                cpu[cordon_cpu::SchedulerTotal], cpu[cordon_cpu::NetTotal], cpu[cordon_cpu::ServerUpdate], cpu[cordon_cpu::LuaGc]);
            record(" sched_calls=%I64u sched_book=%I64u sched_rt=%I64u sched_normal=%I64u level_setup=%I64u level_receive=%I64u level_events=%I64u level_commanders=%I64u level_tail=%I64u",
                cpu[cordon_cpu::SchedulerCalls],cpu[cordon_cpu::SchedulerBookkeeping],cpu[cordon_cpu::SchedulerRealtime],
                cpu[cordon_cpu::SchedulerNormal],cpu[cordon_cpu::Setup],cpu[cordon_cpu::Receive],cpu[cordon_cpu::Events],
                cpu[cordon_cpu::Commanders],cpu[cordon_cpu::LevelTail]);
            record(" query=%I64u sort=%I64u hud=%I64u actor_light=%I64u sector=%I64u occlusion=%I64u object_light=%I64u queue=%I64u glow_light=%I64u candidates=%I64u submissions=%I64u reads=%I64u io=%I64u",
                d[0], d[1], d[2], d[3], d[4], d[5], d[6], d[7], d[8], d[9], d[10], sample.io[0], sample.io[2]);
            for (unsigned i = 0; i < PassCount; ++i)
                record(" r1_%u=%I64u", i, sample.pass[i]);
            record(" shadow_caster=%I64u shadow_receiver=%I64u shadow_draws=%I64u receiver_updates=%I64u receiver_deferred=%I64u scratch_bind=%I64u",
                sample.shadows[spatial_shadow::Casters], sample.shadows[spatial_shadow::Receivers],
                sample.shadows[spatial_shadow::CastDraws], sample.shadows[spatial_shadow::ReceiverUpdates],
                sample.shadows[spatial_shadow::ReceiverDeferred], sample.shadows[spatial_shadow::ScratchBind]);
            record(" stream_vb_wraps=%I64u stream_vb_wait=%I64u stream_ib_wraps=%I64u stream_ib_wait=%I64u",
                sample.stream[spatial_stream::VertexWraps], sample.stream[spatial_stream::VertexWait],
                sample.stream[spatial_stream::IndexWraps], sample.stream[spatial_stream::IndexWait]);
            record(" detail_sync=%I64u detail_draw=%I64u detail_cache=%I64u detail_visibility=%I64u detail_lock_wait=%I64u",
                sample.detail[0], sample.detail[1], sample.detail[2], sample.detail[3], sample.detail[4]);
            record(" hom_reused=%I64u hom_synced=%I64u detail_lod=%I64u opaque_static=%I64u opaque_dynamic=%I64u opaque_static_batch=%I64u opaque_dynamic_batch=%I64u opaque_texture=%I64u opaque_static_items=%I64u opaque_dynamic_items=%I64u opaque_groups=%I64u opaque_passes=%I64u",
                sample.hom[0],sample.hom[1],sample.detail_lod,sample.opaque[0],sample.opaque[1],sample.opaque[2],sample.opaque[3],
                sample.opaque[4],sample.opaque[5],sample.opaque[6],sample.opaque[7],sample.opaque[8]);
            static const char* const labels[] = {"first_bind","device_bind","stream_open",
                "stream_read","create","lock","tail","compact","fallback_read","fallback_upload"};
            record(" queue_bind=%I64u queue_submit=%I64u queue_clear=%I64u queue_calls=%I64u",
                sample.queue_parts[0],sample.queue_parts[1],sample.queue_parts[2],sample.queue_parts[3]);
            C_ASSERT(sizeof(labels)/sizeof(labels[0]) == dds_timing::Count);
            for (unsigned i=0; i<dds_timing::Count; ++i)
                record(" dds_%s_ticks=%I64u dds_%s_calls=%I64u dds_%s_bytes=%I64u",
                    labels[i],sample.texture[i*3],labels[i],sample.texture[i*3+1],labels[i],sample.texture[i*3+2]);
            record("\n");
        }

        u64 static_hom_start[2];
        void end(const char* kind, unsigned index, u64 hz) const
        {
            u32 slices_end[13];
            xr_alife_slice_stats(slices_end);
            alife_drain::Event drains[alife_drain::Capacity];
            u32 dropped;
            const u32 recorded = xr_alife_drain_copy(drains,dropped);
            record("XCEL_VILLAGE_ALIFE_DRAIN_COUNT phase=%s recorded=%u dropped=%u\n",kind,recorded,dropped);
            for (u32 i=0; i<recorded; ++i) {
                const alife_drain::Event& event = drains[i];
                record("XCEL_VILLAGE_ALIFE_DRAIN phase=%s frame=%u queued=%u age=%u remaining=%u respawner=%u ticks=%I64u\n",
                    kind,event.frame,event.queued,event.age,event.remaining,event.respawner,event.ticks);
            }
            u32 deferred_end[9];
            xr_alife_deferred_tick_stats(deferred_end);
            record("XCEL_VILLAGE_DEFERRED_TICK phase=%s requests=%u dispatched=%u parked=%u served=%u cancelled=%u saturated=%u saved=%u max_wait=%u pending_begin=%u pending_end=%u\n",
                kind,deferred_end[0]-deferred_begin[0],deferred_end[1]-deferred_begin[1],
                deferred_end[2]-deferred_begin[2],deferred_end[3]-deferred_begin[3],
                deferred_end[4]-deferred_begin[4],deferred_end[5]-deferred_begin[5],
                deferred_end[6]-deferred_begin[6],deferred_end[7],deferred_begin[8],deferred_end[8]);
            record("XCEL_VILLAGE_SLICES phase=%s started=%u completed=%u requested=%u visited=%u exhausted=%u cancelled=%u cancelled_batches=%u continuations=%u forced_tick=%u forced_save=%u busy_save=%u max_age=%u pending_begin=%u pending_end=%u\n",
                kind,slices_end[0]-slices_begin[0],slices_end[1]-slices_begin[1],
                slices_end[2]-slices_begin[2],slices_end[3]-slices_begin[3],
                slices_end[4]-slices_begin[4],slices_end[5]-slices_begin[5],
                slices_end[6]-slices_begin[6],slices_end[7]-slices_begin[7],
                slices_end[8]-slices_begin[8],slices_end[9]-slices_begin[9],
                slices_end[10]-slices_begin[10],slices_end[11],slices_begin[12],slices_end[12]);
            xr_client_update_measure(false);
            if (trace_client) {
                record("XCEL_VILLAGE_CLIENT_TOTAL phase=%s calls=%I64u ticks=%I64u\n", kind, client_calls, client_ticks);
                client_fields(kind, "peak", longest_client);
            }
            xr_alife_measure_enable(false);
            xr_r1_opaque_measure(false);
            u64 batch[r1_batch_lookup::Fields];
            r1_batch_lookup::xr_r1_batch_sample(batch);
            u64 static_hom_done[2];
            xr_r1_static_hom_cost(static_hom_done);
            record("XCEL_STATIC_HOM phase=%s reused=%I64u synced=%I64u\n",
                kind,static_hom_done[0]-static_hom_start[0],static_hom_done[1]-static_hom_start[1]);
            primary_bone_key_profile::xr_primary_bone_key_measure(false);
            u64 keys[primary_bone_key_profile::Fields];
            primary_bone_key_profile::xr_primary_bone_key_read(keys);
            if (keys[0] || keys[1])
                record("XCEL_BONE_KEYS phase=%s primary=%I64u additive=%I64u decoded_primary=%I64u\n",
                    kind,keys[0],keys[1],keys[2]);
            if (batch[r1_batch_lookup::MatrixCalls])
                record("XCEL_R1_BATCH phase=%s matrix=%I64u hit=%I64u checked=%I64u different=%I64u matrix_ticks=%I64u sorted=%I64u depth_repeat=%I64u sorted_ticks=%I64u particle=%I64u particle_ticks=%I64u skeleton=%I64u bone_ticks=%I64u\n",
                    kind,batch[0],batch[1],batch[2],batch[3],batch[4],batch[5],batch[6],batch[7],
                    batch[8],batch[9],batch[10],batch[11]);
            r1_queue_breakdown::xr_r1_queue_measure(false);
            r1_queue_breakdown::Peak queue_peak;
            r1_queue_breakdown::xr_r1_queue_peak(&queue_peak);
            if (queue_peak.frame)
                record("XCEL_R1_QUEUE_PEAK phase=%s frame=%u object=%u type=%u bind=%I64u submit=%I64u clear=%I64u name=%s\n",
                    kind,queue_peak.frame,queue_peak.object_id,queue_peak.visual_type,
                    queue_peak.ticks[0],queue_peak.ticks[1],queue_peak.ticks[2],queue_peak.name);
            dds_timing::measure_dds(false);
            u64 compact_tail_end[compact_tail::Count];
            xr_compact_tail_snapshot(compact_tail_end);
            record("XCEL_VILLAGE_COMPACT_TAIL phase=%s opened=%I64u headers=%I64u uploads=%I64u stock=%I64u checked=%I64u different=%I64u bytes=%I64u saved=%I64u\n",kind,compact_tail_end[compact_tail::Opened]-compact_tail_start[compact_tail::Opened],compact_tail_end[compact_tail::Headers]-compact_tail_start[compact_tail::Headers],compact_tail_end[compact_tail::Uploaded]-compact_tail_start[compact_tail::Uploaded],compact_tail_end[compact_tail::Stock]-compact_tail_start[compact_tail::Stock],compact_tail_end[compact_tail::Checked]-compact_tail_start[compact_tail::Checked],compact_tail_end[compact_tail::Different]-compact_tail_start[compact_tail::Different],compact_tail_end[compact_tail::Bytes]-compact_tail_start[compact_tail::Bytes],compact_tail_end[compact_tail::Saved]-compact_tail_start[compact_tail::Saved]);
            level_gc_profile::finish(kind,record);
            gc_slice_fields("XCEL_VILLAGE_LUA_SLICE",kind,lua_slice_start);
            cell_shader_pair::Stats shader;
            xr_cell_shader_snapshot(shader);
            record("XCEL_VILLAGE_CELL_SHADER phase=%s scopes=%I64u native=%I64u generated=%I64u repeated=%I64u skipped=%I64u checked=%I64u mismatch=%I64u native_ticks=%I64u generated_ticks=%I64u depth=%u\n",
                kind,shader.scopes-shader_start.scopes,shader.native-shader_start.native,shader.generated-shader_start.generated,
                shader.repeated-shader_start.repeated,shader.skipped-shader_start.skipped,shader.checked-shader_start.checked,
                shader.mismatch-shader_start.mismatch,shader.native_ticks-shader_start.native_ticks,
                shader.generated_ticks-shader_start.generated_ticks,shader.depth);
            cell_visual_lookup::Stats lookup;
            xr_cell_visual_lookup_snapshot(lookup);
            const cell_visual_lookup::Stats& orig = visual_lookup_start;
            record("XCEL_VILLAGE_VISUAL_LOOKUP phase=%s calls=%I64u dense=%I64u missing=%I64u probes=%I64u checked=%I64u mismatch=%I64u ticks=%I64u capacity=%u entries=%u\n",
                kind,lookup.calls-orig.calls,lookup.dense-orig.dense,lookup.missing-orig.missing,
                lookup.probes-orig.probes,lookup.compared-orig.compared,lookup.mismatches-orig.mismatches,
                lookup.ticks-orig.ticks,lookup.capacity,lookup.entries);
            UserdataSpanStats span;
            xr_userdata_span_snapshot(&span);
            const UserdataSpanStats& before = userdata_span_start;
            record("XCEL_USERDATA_SPANS phase=%s advances=%u inspected=%u eligible=%u spans=%u skipped=%u used=%u ticks=%I64u peak_session=%I64u\n",
                kind,span.advances-before.advances,span.inspected-before.inspected,span.eligible-before.eligible,
                span.spans-before.spans,span.skipped-before.skipped,span.used-before.used,
                span.prepare_ticks-before.prepare_ticks,span.peak_prepare);
            asset_spawn_detail::Read archive_dds_end;
            xr_archive_dds_detail(&archive_dds_end);
            r1_dds_ahead::Stats warm;
            xr_dds_ahead_stats(&warm);
            record("XCEL_VILLAGE_DDS_AHEAD phase=%s queued=%u ready=%u stream_hits=%u full_hits=%u bytes=%I64u\n",
                kind,warm.queued-dds_ahead_begin.queued,warm.ready-dds_ahead_begin.ready,
                warm.stream_hits-dds_ahead_begin.stream_hits,warm.full_hits-dds_ahead_begin.full_hits,
                warm.read_bytes-dds_ahead_begin.read_bytes);
            record("XCEL_VILLAGE_DDS_ARCHIVE phase=%s calls=%I64u borrowed=%I64u fallback=%I64u bytes=%I64u ticks=%I64u\n",
                kind,archive_dds_end.calls-archive_dds_begin.calls,archive_dds_end.borrowed-archive_dds_begin.borrowed,
                archive_dds_end.fallback-archive_dds_begin.fallback,archive_dds_end.bytes-archive_dds_begin.bytes,
                archive_dds_end.ticks-archive_dds_begin.ticks);
            u32 retained, fallback_reads;
            const dds_fallback_trace::Sample* fallbacks = dds_fallback_trace::finish(retained, fallback_reads);
            if (fallback_reads) {
                record("XCEL_VILLAGE_DDS_FALLBACK_TOTAL phase=%s total=%u retained=%u\n",
                    kind,fallback_reads,retained);
                for (u32 i=0; i<retained; ++i) {
                    const dds_fallback_trace::Sample& row = fallbacks[i];
                    record("XCEL_VILLAGE_DDS_FALLBACK phase=%s frame=%u ticks=%I64u bytes=%u stored=%u archive=%u ok=%u lookup=%I64u validate=%I64u allocate=%I64u read=%I64u reader=%I64u reason=%s name=%s\n",
                        kind,row.frame,row.ticks,row.bytes,row.stored,row.archive,row.read_ok,
                        row.open.lookup,row.open.validate,row.open.allocate,row.open.read,row.open.reader,
                        dds_fallback_trace::label(row.reason),row.name);
                }
            }
            u32 admission_end[2];
            xr_zone_admission_dispatch(admission_end);
            record("XCEL_VILLAGE_ZONE_DISPATCH phase=%s direct=%u dispatched=%u\n",
                kind,admission_end[0]-admission_start[0],admission_end[1]-admission_start[1]);
            r1_bind_spike::Sample bind_spike;
            xr_bind_spike_read(&bind_spike);
            record("XCEL_VILLAGE_BIND_SINGLE phase=%s frame=%u stage=%u ticks=%I64u calls=%u bind_frames=%u over1ms=%u fences=%u prior_pending=%u prior_pending_on_peak_frame=%u marker_pending_at_peak_return=%u tex_crc=%08x\n",
                kind,bind_spike.frame,bind_spike.stage,bind_spike.peak_ticks,bind_spike.calls,bind_spike.frames,
                bind_spike.threshold_count,bind_spike.fence_total,bind_spike.prior_pending,
                bind_spike.peak_fence_waiting_at_start,bind_spike.peak_fence_pending_at_return,
                crc32(bind_spike.texture,xr_strlen(bind_spike.texture)));
            xr_respawn_spawn_trace_enable(false);
            const alife_schedule_trace::Sample& object = longest_schedule.objects.longest;
            record("XCEL_VILLAGE_SCHEDULE phase=%s calls=%u active_frames=%u sweeps=%u limit=%u frame=%u ticks=%I64u object=%u section=%s label=%s",
                kind, schedule_calls, schedule_frames, schedule_sweeps, schedule_limit, longest_schedule.frame,
                object.elapsed, object.id, object.section[0] ? object.section : "-", object.name[0] ? object.name : "-");
            for (unsigned i = 0; i < respawn_spawn_trace::Count; ++i)
                record(" spawn_%u_calls=%u spawn_%u_ticks=%I64u", i, longest_schedule.spawn.phase[i].calls,
                    i, longest_schedule.spawn.phase[i].ticks);
            record("\n");
            brain_profile.write(kind,longest_schedule);
            write_brain_phases(kind);
            if (trace_scheduler) {
                scheduler_window(kind);
                record("XCEL_ENGINE_SCHEDULER_PEAK phase=%s frame=%u ticks=%I64u alife=%I64u",
                    kind,longest_engine_scheduler.number,longest_engine_scheduler.time,longest_engine_scheduler.work.scheduled);
                fields(longest_engine_scheduler.delta);
                record("XCEL_ENGINE_UPDATE_PEAK phase=%s frame=%u ticks=%I64u alife=%I64u",
                    kind,longest_engine_update.number,longest_engine_update.time,longest_engine_update.work.scheduled);
                fields(longest_engine_update.delta);
            }
            Sample total;
            delta(total, previous, start);
            record("SPATIAL_FRAME_COST kind=%s index=%u hz=%I64u frames=%u balanced=%u online=%u offline=%u switch=%I64u scheduled=%I64u",
                kind, index, hz, frames, balanced, online, offline, switching, scheduled);
            fields(total);
            record("XCEL_VILLAGE_RESPAWN phase=%s", kind);
            for (unsigned i = 0; i < respawn_spawn_trace::Count; ++i)
                record(" spawn_%u_calls=%u spawn_%u_ticks=%I64u", i, spawn_window.phase[i].calls,
                    i, spawn_window.phase[i].ticks);
            record("\n");
            if (longest_texture.time) {
                record("XCEL_VILLAGE_DDS phase=%s frame=%u ticks=%I64u",kind,longest_texture.number,longest_texture.time);
                fields(longest_texture.delta);
            }
            if (longest_bind.time) {
                record("XCEL_VILLAGE_DEVICE_BIND phase=%s frame=%u ticks=%I64u",kind,longest_bind.number,longest_bind.time);
                fields(longest_bind.delta);
            }
            if (longest_opaque.time) {
                record("XCEL_VILLAGE_OPAQUE phase=%s frame=%u ticks=%I64u angle_x=%.4f angle_z=%.4f",
                    kind,longest_opaque.number,longest_opaque.time,longest_opaque.delta.camera.x,longest_opaque.delta.camera.z);
                fields(longest_opaque.delta);
            }
            if (longest_detail.time) {
                record("XCEL_VILLAGE_DETAIL phase=%s frame=%u ticks=%I64u", kind, longest_detail.number, longest_detail.time);
                fields(longest_detail.delta);
            }
            for (unsigned i = 0; i < SlowCount && slow[i].time; ++i) {
                const Frame& frame = slow[i];
                record("SPATIAL_FRAME_SLOW kind=%s index=%u frame=%u ticks=%I64u online=%u offline=%u switch=%I64u scheduled=%I64u",
                    kind, index, frame.number, frame.time, frame.work.online, frame.work.offline, frame.work.switching, frame.work.scheduled);
                fields(frame.delta);
                if (trace_client)
                    client_fields(kind, "slow", frame);
            }
        }
    } spatial_frame_profile;
