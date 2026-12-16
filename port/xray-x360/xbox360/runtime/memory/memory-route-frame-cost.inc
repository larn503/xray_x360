// Sample existing engine counters only at the two ends of each route interval.
#include "memory-route-r1-cost.inc"

struct MemoryRouteFrameCost {
    enum { Kept = 4 };
    struct Sample {
        u64 phase[9], cpu[cordon_cpu::Count], io[4], vertex[15];
        MemoryRouteR1Cost r1;
        u32 cell[6];
        u64 clock;
        u32 frame;
    };
    struct Interval {
        u64 ticks, update, render, present, join, scheduler, scheduler_rt, scheduler_normal, scheduler_bookkeeping, objects;
        u64 dynamic, opaque, detail, geom_io, vertex_bank_wait, vertex_bank_lock, scheduled, switching;
        u32 from, to, cell_reads, sweeps, online, offline;
        MemoryRouteR1Cost r1;
    };

    Sample previous;
    Interval longest[Kept], total;
    u32 frames, unbalanced, over33, over50;

    static void read(Sample& out,u64 now)
    {
        out.clock=now;
        out.frame=Device.dwFrame;
        xr_sample_frame_phases(now,out.phase);
        out.r1.read();
        xr_cordon_cpu_profile_sample(out.cpu);
        geometry_io_sample(out.io);
        preview_vertex_cost(out.vertex);
        xr_cell_read_stats(out.cell);
    }

    void begin(u64 now,u64 hz)
    {
        ZeroMemory(this,sizeof(*this));
        xr_alife_measure_enable(true);
        if (gameplay_route_r1_cost) MemoryRouteR1Cost::begin();
        if (gameplay_route_scheduler) {
            scheduler_frame::begin();
            scheduler_detail::beginWindow();
            scheduler_dwell::begin(hz);
        }
        read(previous,now);
        total.from=previous.frame;
    }

    void add(u64 now,u64 hz)
    {
        Sample current={};
        read(current,now);
        alife_work::Frame life;
        xr_alife_measure_take(&life);
        Interval f={};
        f.ticks=current.clock-previous.clock;
        f.from=previous.frame;
        f.to=current.frame;
        f.update=current.phase[1]-previous.phase[1];
        f.render=current.phase[4]-previous.phase[4];
        f.present=current.phase[6]-previous.phase[6];
        f.join=current.phase[7]-previous.phase[7];
        f.scheduler=current.cpu[cordon_cpu::SchedulerTotal]-previous.cpu[cordon_cpu::SchedulerTotal];
        f.scheduler_rt=current.cpu[cordon_cpu::SchedulerRealtime]-previous.cpu[cordon_cpu::SchedulerRealtime];
        f.scheduler_normal=current.cpu[cordon_cpu::SchedulerNormal]-previous.cpu[cordon_cpu::SchedulerNormal];
        f.scheduler_bookkeeping=current.cpu[cordon_cpu::SchedulerBookkeeping]-previous.cpu[cordon_cpu::SchedulerBookkeeping];
        f.objects=current.cpu[cordon_cpu::Objects]-previous.cpu[cordon_cpu::Objects];
        f.dynamic=current.r1.pass[4]-previous.r1.pass[4];
        f.opaque=current.r1.pass[8]-previous.r1.pass[8];
        f.detail=current.r1.pass[9]-previous.r1.pass[9];
        if (gameplay_route_r1_cost) f.r1.collect(total.r1,current.r1,previous.r1);
        f.geom_io=current.io[2]-previous.io[2];
        f.vertex_bank_wait=current.vertex[2]-previous.vertex[2];
        f.vertex_bank_lock=current.vertex[3]-previous.vertex[3];
        f.cell_reads=current.cell[1]-previous.cell[1];
        f.scheduled=life.scheduled;
        f.switching=life.switching;
        f.sweeps=life.sweeps;
        f.online=life.online;
        f.offline=life.offline;
        u64 phases=0;
        for (u32 i=0;i<_countof(current.phase);++i) phases+=current.phase[i]-previous.phase[i];
        if (phases!=f.ticks || f.to!=f.from+1) ++unbalanced;
        ++frames;
        if (f.ticks*30>hz) ++over33;
        if (f.ticks*20>hz) ++over50;
        total.to=f.to;
        total.ticks+=f.ticks;
        total.update+=f.update;
        total.render+=f.render;
        total.present+=f.present;
        total.join+=f.join;
        total.scheduler+=f.scheduler;
        total.scheduler_rt+=f.scheduler_rt;
        total.scheduler_normal+=f.scheduler_normal;
        total.scheduler_bookkeeping+=f.scheduler_bookkeeping;
        total.objects+=f.objects;
        total.dynamic+=f.dynamic;
        total.opaque+=f.opaque;
        total.detail+=f.detail;
        total.geom_io+=f.geom_io;
        total.vertex_bank_wait+=f.vertex_bank_wait;
        total.vertex_bank_lock+=f.vertex_bank_lock;
        total.cell_reads+=f.cell_reads;
        total.scheduled+=f.scheduled;
        total.switching+=f.switching;
        total.sweeps+=f.sweeps;
        total.online+=f.online;
        total.offline+=f.offline;
        if (f.ticks>longest[Kept-1].ticks) {
            u32 slot=Kept-1;
            while (slot && f.ticks>longest[slot-1].ticks) {
                longest[slot]=longest[slot-1];
                --slot;
            }
            longest[slot]=f;
        }
        previous=current;
    }

    static void write(LPCSTR kind,u32 visit,u32 waypoint,u32 index,const Interval& f)
    {
        record("CORDON_ROUTE_PROFILE kind=%s visit=%u waypoint=%u index=%u from=%u to=%u ticks=%I64u update=%I64u render=%I64u present=%I64u join=%I64u scheduler=%I64u scheduler_rt=%I64u scheduler_normal=%I64u scheduler_bookkeeping=%I64u objects=%I64u dynamic=%I64u opaque=%I64u detail=%I64u geom_io=%I64u vertex_bank_wait=%I64u vertex_bank_lock=%I64u cell_reads=%u scheduled=%I64u switching=%I64u sweeps=%u online=%u offline=%u\n",
            kind,visit,waypoint,index,f.from,f.to,f.ticks,f.update,f.render,f.present,f.join,
            f.scheduler,f.scheduler_rt,f.scheduler_normal,f.scheduler_bookkeeping,f.objects,
            f.dynamic,f.opaque,f.detail,f.geom_io,f.vertex_bank_wait,f.vertex_bank_lock,f.cell_reads,
            f.scheduled,f.switching,f.sweeps,f.online,f.offline);
        if (gameplay_route_r1_cost) f.r1.write(kind,visit,waypoint,index,f.to);
    }

    static void report_scheduler(u32 visit,u32 waypoint)
    {
        const scheduler_frame::Window& rt=scheduler_frame::end();
        const scheduler_detail::Window& normal=scheduler_detail::endWindow();
        const scheduler_dwell::Window& slow=scheduler_dwell::end();
        record("CORDON_ROUTE_SCHEDULER visit=%u waypoint=%u calls_rt=%u peak_rt=%I64u frame_rt=%u vtable_rt=%08x calls_normal=%u normal_ticks=%I64u slow=%u dropped=%u\n",
            visit,waypoint,rt.realtime_calls,rt.realtime_max_ticks,rt.realtime_frame,rt.realtime_vtable,
            normal.calls[scheduler_detail::Update],normal.ticks[scheduler_detail::Update],slow.count,slow.dropped);
        for (u32 i=0;i<slow.count;++i) {
            const scheduler_dwell::Event& e=slow.events[i];
            record("CORDON_ROUTE_SCHEDULED_OBJECT visit=%u waypoint=%u index=%u frame=%u id=%u vtable=%08x ticks=%I64u delta_ms=%u\n",
                visit,waypoint,i,e.frame,e.id,e.vtable,e.ticks,e.updateDelta);
        }
    }

    void end(u32 visit,u32 waypoint,u64 hz) const
    {
        xr_alife_measure_enable(false);
        if (gameplay_route_r1_cost) MemoryRouteR1Cost::end(visit,waypoint);
        if (gameplay_route_scheduler) report_scheduler(visit,waypoint);
        record("CORDON_ROUTE_PROFILE_WINDOW visit=%u waypoint=%u frames=%u unbalanced=%u over33=%u over50=%u hz=%I64u\n",
            visit,waypoint,frames,unbalanced,over33,over50,hz);
        write("total",visit,waypoint,0,total);
        for (u32 i=0;i<Kept;++i) write("slow",visit,waypoint,i,longest[i]);
    }
};
