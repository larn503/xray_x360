struct MemoryRouteR1Cost {
    u64 pass[18], opaque[9], queue[r1_queue_breakdown::Fields];
    u64 dds[dds_timing::Fields], stream[spatial_stream::Count];

    void read()
    {
        xr_r1_pass_totals(pass);
        if (gameplay_route_r1_cost) {
            xr_r1_opaque_cost(opaque);
            r1_queue_breakdown::xr_r1_queue_snapshot(queue);
            dds_timing::snapshot_dds(dds);
            xr_spatial_stream_sample(stream);
        }
    }

    template <size_t N>
    static void delta(u64 (&out)[N],u64 (&total)[N],const u64 (&end)[N],const u64 (&begin)[N])
    {
        for (u32 i=0;i<N;++i) {
            out[i]=end[i]-begin[i];
            total[i]+=out[i];
        }
    }

    void collect(MemoryRouteR1Cost& total,const MemoryRouteR1Cost& end,const MemoryRouteR1Cost& begin)
    {
        delta(pass,total.pass,end.pass,begin.pass);
        delta(opaque,total.opaque,end.opaque,begin.opaque);
        delta(queue,total.queue,end.queue,begin.queue);
        delta(dds,total.dds,end.dds,begin.dds);
        delta(stream,total.stream,end.stream,begin.stream);
    }

    static void begin()
    {
        xr_r1_opaque_measure(true);
        r1_queue_breakdown::xr_r1_queue_measure(true);
        xr_bind_spike_reset();
        dds_timing::measure_dds(true);
    }

    static void end(u32 visit,u32 waypoint)
    {
        dds_timing::measure_dds(false);
        r1_queue_breakdown::xr_r1_queue_measure(false);
        xr_r1_opaque_measure(false);
        r1_bind_spike::Sample bind;
        xr_bind_spike_read(&bind);
        r1_queue_breakdown::Peak peak;
        r1_queue_breakdown::xr_r1_queue_peak(&peak);
        record("CORDON_ROUTE_R1_PEAK visit=%u waypoint=%u bind_frame=%u bind_stage=%u bind_ticks=%I64u bind_calls=%u fences=%u texture_crc=%08x queue_frame=%u queue_object=%u queue_type=%u queue_bind=%I64u queue_submit=%I64u queue_clear=%I64u\n",
            visit,waypoint,bind.frame,bind.stage,bind.peak_ticks,bind.calls,bind.fence_total,
            crc32(bind.texture,xr_strlen(bind.texture)),peak.frame,peak.object_id,peak.visual_type,
            peak.ticks[0],peak.ticks[1],peak.ticks[2]);
    }

    void write(LPCSTR kind,u32 visit,u32 waypoint,u32 index,u32 frame) const
    {
        record("CORDON_ROUTE_R1_PASSES kind=%s visit=%u waypoint=%u index=%u frame=%u",
            kind,visit,waypoint,index,frame);
        for (u32 i=0;i<_countof(pass);++i) record(" pass_%u=%I64u",i,pass[i]);
        record("\n");
        record("CORDON_ROUTE_R1_QUEUES kind=%s visit=%u waypoint=%u index=%u frame=%u static_ticks=%I64u dynamic_ticks=%I64u static_batch=%I64u dynamic_batch=%I64u texture=%I64u static_items=%I64u dynamic_items=%I64u groups=%I64u passes=%I64u queue_bind=%I64u queue_submit=%I64u queue_clear=%I64u queue_calls=%I64u vb_wraps=%I64u vb_wait=%I64u ib_wraps=%I64u ib_wait=%I64u\n",
            kind,visit,waypoint,index,frame,opaque[0],opaque[1],opaque[2],opaque[3],opaque[4],opaque[5],opaque[6],opaque[7],opaque[8],
            queue[0],queue[1],queue[2],queue[3],stream[0],stream[1],stream[2],stream[3]);
        static const char* const stages[] = {"first_bind","device_bind","stream_open","stream_read","create",
            "lock","tail","compact","fallback_read","fallback_upload"};
        C_ASSERT(_countof(stages)==dds_timing::Count);
        record("CORDON_ROUTE_R1_DDS kind=%s visit=%u waypoint=%u index=%u frame=%u",kind,visit,waypoint,index,frame);
        for (u32 i=0;i<_countof(stages);++i)
            record(" %s=%I64u %s_calls=%I64u",stages[i],dds[3*i],stages[i],dds[3*i+1]);
        record("\n");
    }
};
