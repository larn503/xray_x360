#include "../spatial/sector_trace.h"
#include "../spatial/spatial_origin.h"
#include "../audio/sound_source_trace.h"
#include "../audio/sound_lookup_trace.h"
#include "worker_callbacks.h"
#include "../simulation/alife_work.h"
#include "../simulation/alife_brain_trace.h"
#include "../simulation/alife_schedule_trace.h"
#include "../simulation/respawn_spawn_trace.h"

struct DwellSpikeTrace {
    enum { PhaseCount=9, R1PassCount=18, DynamicFields=11, Limit=16 };
    struct Source {
        u64 phases[PhaseCount], workers[cordon_worker::Count], cpu[cordon_cpu::Count], io[4];
        u64 r1[R1PassCount], dynamic[DynamicFields];
        restriction_timing::Snapshot restrictions;
        script_ini_reuse::SessionStats ini;
    };
    struct Frame {
        u32 from, to;
        u64 interval, phases[PhaseCount], workers[cordon_worker::Count], cpu[cordon_cpu::Count], io[4];
        u64 r1[R1PassCount], dynamic[DynamicFields];
        restriction_timing::Snapshot restrictions;
        sector_trace::Sample sectors;
        sound_source_trace::Frame audio;
        sound_lookup::Frame soundLookup;
        worker_callbacks::Sample callback;
        alife_work::Frame alife;
        alife_brain_trace::Frame brains;
        alife_schedule_trace::Frame scheduled;
        respawn_spawn_trace::Frame spawn;
        u64 iniTicks;
        u32 iniReads, iniHits;
    };

    Source previous;
    Frame longest[Limit];
    u32 balanced, unbalanced, badWorker, from, invalidSectors;
    u64 last, switchTicks, scheduledTicks;
    u32 sweeps, visited, online, offline, levelSize, scheduleSize, scheduleLimit;

    static void sample(Source& source,u64 now)
    {
        xr_sample_frame_phases(now,source.phases);
        xr_r1_pass_totals(source.r1);
        xr_cordon_dynamic_profile(source.dynamic);
        xr_cordon_worker_sample(source.workers);
        xr_cordon_cpu_profile_sample(source.cpu);
        geometry_io_sample(source.io);
        xr_restriction_trace_sample(&source.restrictions);
        source.ini=xr_script_ini_session_stats();
    }

    void begin(u64 now)
    {
        ZeroMemory(this,sizeof(*this));
        xr_restriction_trace_begin();
        xr_sector_trace_configure(true);
        xr_spatial_origin_begin();
        xr_sound_source_trace_enable(true);
        xr_sound_lookup_enable(true);
        xr_worker_callbacks_enable(true);
        xr_alife_measure_enable(true);
        xr_respawn_spawn_trace_enable(true);
        sample(previous,now);
        from=Device.dwFrame;
        last=now;
    }

    void add(u64 now,u64 hz)
    {
        if (now<=last) return;
        Source current;
        sample(current,now);
        Frame frame;
        frame.from=from;
        frame.to=Device.dwFrame;
        frame.interval=now-last;
        xr_sector_trace_take(&frame.sectors);
        xr_sound_source_trace_take(&frame.audio);
        xr_sound_lookup_take(&frame.soundLookup);
        xr_worker_callbacks_take(&frame.callback);
        xr_alife_measure_take(&frame.alife);
        xr_alife_brain_trace_take(&frame.brains);
        xr_alife_schedule_trace_take(&frame.scheduled);
        xr_respawn_spawn_trace_take(&frame.spawn);
        switchTicks+=frame.alife.switching;
        scheduledTicks+=frame.alife.scheduled;
        sweeps+=frame.alife.sweeps;
        visited+=frame.alife.visited;
        online+=frame.alife.online;
        offline+=frame.alife.offline;
        if (frame.alife.sweeps) {
            levelSize=frame.alife.level_size;
            scheduleSize=frame.alife.scheduled_size;
            scheduleLimit=frame.alife.scheduled_limit;
        }
        invalidSectors+=frame.sectors.invalid;
        u64 phaseTotal=0;
        for (unsigned i=0;i<PhaseCount;++i) {
            frame.phases[i]=current.phases[i]-previous.phases[i];
            phaseTotal+=frame.phases[i];
        }
        if (phaseTotal==frame.interval) ++balanced;
        else ++unbalanced;
        for (unsigned i=0;i<cordon_worker::Count;++i) frame.workers[i]=current.workers[i]-previous.workers[i];
        if (frame.workers[cordon_worker::Frames]!=1 || frame.workers[cordon_worker::InvalidStamps]) ++badWorker;
        if (frame.interval*30>hz && frame.interval>longest[Limit-1].interval) {
            for (unsigned i=0;i<cordon_cpu::Count;++i) frame.cpu[i]=current.cpu[i]-previous.cpu[i];
            for (unsigned i=0;i<_countof(frame.io);++i) frame.io[i]=current.io[i]-previous.io[i];
            for (unsigned i=0;i<R1PassCount;++i) frame.r1[i]=current.r1[i]-previous.r1[i];
            for (unsigned i=0;i<DynamicFields;++i) frame.dynamic[i]=current.dynamic[i]-previous.dynamic[i];
            for (unsigned i=0;i<restriction_timing::Count;++i) {
                frame.restrictions.timing[i].ticks=current.restrictions.timing[i].ticks-previous.restrictions.timing[i].ticks;
                frame.restrictions.timing[i].calls=current.restrictions.timing[i].calls-previous.restrictions.timing[i].calls;
            }
            frame.restrictions.visited=current.restrictions.visited-previous.restrictions.visited;
            frame.restrictions.removed=current.restrictions.removed-previous.restrictions.removed;
            frame.iniTicks=current.ini.ticks-previous.ini.ticks;
            frame.iniReads=current.ini.reads-previous.ini.reads;
            frame.iniHits=current.ini.hits-previous.ini.hits;
            unsigned slot=Limit-1;
            while (slot && longest[slot-1].interval<frame.interval) {
                longest[slot]=longest[slot-1];
                --slot;
            }
            longest[slot]=frame;
        }
        previous=current;
        from=Device.dwFrame;
        last=now;
    }

    void end(const char* name) const
    {
        xr_restriction_trace_end();
        xr_sector_trace_configure(false);
        xr_sound_source_trace_enable(false);
        xr_sound_lookup_enable(false);
        xr_worker_callbacks_enable(false);
        xr_alife_measure_enable(false);
        xr_respawn_spawn_trace_enable(false);
        record("CORDON_ALIFE_WORK name=%s budget_us=%I64u sweeps=%u visited=%u online=%u offline=%u switching=%I64u scheduled=%I64u level_size=%u schedule_size=%u schedule_limit=%u\n",
            name,xr_alife_switch_budget_us(),sweeps,visited,online,offline,switchTicks,scheduledTicks,levelSize,scheduleSize,scheduleLimit);
        spatial_origin::Snapshot origins;
        xr_spatial_origin_end(&origins);
        record("CORDON_ORIGIN_SUMMARY name=%s groups=%u overflow=%u\n",name,origins.count,origins.overflow);
        for (u32 i=0;i<origins.count;++i) {
            const spatial_origin::Sample& s=origins.entries[i];
            record("CORDON_SPATIAL_ORIGIN name=%s type=%s flags=%08x count=%u first=%u last=%u multiple=%u sector=%u point=%08x,%08x,%08x sphere=%08x,%08x,%08x radius=%08x\n",
                name,s.type,s.flags,s.count,s.first_frame,s.last_frame,unsigned(s.multiple_objects),unsigned(s.has_sector),
                s.point[0],s.point[1],s.point[2],s.sphere[0],s.sphere[1],s.sphere[2],s.radius);
        }
        record("CORDON_SECTOR_INVALID name=%s count=%u\n",name,invalidSectors);
        record("CORDON_SPIKE_SUMMARY name=%s balanced=%u unbalanced=%u worker_invalid=%u visited=%I64u removed=%I64u\n",
            name,balanced,unbalanced,badWorker,previous.restrictions.visited,previous.restrictions.removed);
        for (unsigned phase=0;phase<restriction_timing::Count;++phase) {
            const restriction_timing::Timing& item=previous.restrictions.timing[phase];
            record("CORDON_RESTRICTION_TOTAL name=%s phase=%u calls=%I64u ticks=%I64u\n",name,phase,item.calls,item.ticks);
        }
        for (unsigned index=0;index<Limit && longest[index].interval;++index) {
            const Frame& f=longest[index];
            record("CORDON_SPIKE name=%s index=%u from=%u to=%u ticks=%I64u phases=%I64u,%I64u,%I64u,%I64u,%I64u,%I64u,%I64u,%I64u,%I64u worker_frames=%I64u worker_invalid=%I64u worker_fallback=%I64u worker_start=%I64u worker_parallel=%I64u worker_mt=%I64u worker_handoff=%I64u cpu_scheduler=%I64u cpu_objects=%I64u cpu_luagc=%I64u geom_bytes=%I64u geom_ticks=%I64u ini_reads=%u ini_hits=%u ini_ticks=%I64u visited=%I64u removed=%I64u\n",
                name,index,f.from,f.to,f.interval,f.phases[0],f.phases[1],f.phases[2],f.phases[3],f.phases[4],f.phases[5],f.phases[6],f.phases[7],f.phases[8],
                f.workers[cordon_worker::Frames],f.workers[cordon_worker::InvalidStamps],f.workers[cordon_worker::FallbackFrames],
                f.workers[cordon_worker::JoinStartup],f.workers[cordon_worker::JoinParallel],f.workers[cordon_worker::JoinFrameMT],
                f.workers[cordon_worker::JoinHandoff],f.cpu[cordon_cpu::SchedulerTotal],f.cpu[cordon_cpu::Objects],f.cpu[cordon_cpu::LuaGc],
                f.io[1],f.io[2],f.iniReads,f.iniHits,f.iniTicks,f.restrictions.visited,f.restrictions.removed);
            record("CORDON_SPIKE_DYNAMIC name=%s index=%u query=%I64u sort=%I64u hud=%I64u actor_light=%I64u sector=%I64u occlusion=%I64u object_light=%I64u queue=%I64u glow_light=%I64u candidates=%I64u submissions=%I64u\n",
                name,index,f.dynamic[0],f.dynamic[1],f.dynamic[2],f.dynamic[3],f.dynamic[4],f.dynamic[5],
                f.dynamic[6],f.dynamic[7],f.dynamic[8],f.dynamic[9],f.dynamic[10]);
            const u64* cpu=f.cpu;
            record("CORDON_SPIKE_LEVEL name=%s index=%u level_calls=%I64u level_ticks=%I64u setup=%I64u receive=%I64u events=%I64u objects=%I64u script=%I64u commanders=%I64u tail=%I64u net_calls=%I64u net_ticks=%I64u net_other=%I64u client_send=%I64u server=%I64u\n",
                name,index,cpu[cordon_cpu::LevelCalls],cpu[cordon_cpu::LevelTotal],cpu[cordon_cpu::Setup],cpu[cordon_cpu::Receive],
                cpu[cordon_cpu::Events],cpu[cordon_cpu::Objects],cpu[cordon_cpu::Script],cpu[cordon_cpu::Commanders],cpu[cordon_cpu::LevelTail],
                cpu[cordon_cpu::NetCalls],cpu[cordon_cpu::NetTotal],cpu[cordon_cpu::NetOther],cpu[cordon_cpu::ClientSend],cpu[cordon_cpu::ServerUpdate]);
            const alife_work::Frame& alife=f.alife;
            record("CORDON_SPIKE_ALIFE name=%s index=%u sweeps=%u visited=%u online=%u offline=%u switching=%I64u scheduled=%I64u\n",
                name,index,alife.sweeps,alife.visited,alife.online,alife.offline,alife.switching,alife.scheduled);
            for (unsigned kind=0;kind<alife_brain_trace::Count;++kind) {
                const alife_brain_trace::Sample& brain=f.brains.rows[kind];
                record("CORDON_SPIKE_BRAIN name=%s index=%u kind=%u calls=%u ticks=%I64u longest=%I64u object=%u vertex=%u\n",
                    name,index,kind,brain.calls,brain.ticks,brain.longest,brain.object,brain.vertex);
            }
            const alife_schedule_trace::Frame& scheduled = f.scheduled;
            const alife_schedule_trace::Sample& top = scheduled.longest;
            record("CORDON_SPIKE_SCHEDULE name=%s index=%u calls=%u ticks=%I64u longest=%I64u object=%u section=%s label=%s\n",
                name,index,scheduled.calls,scheduled.ticks,top.elapsed,top.id,top.section[0]?top.section:"-",top.name[0]?top.name:"-");
            for (unsigned phase=0;phase<respawn_spawn_trace::Count;++phase) {
                const respawn_spawn_trace::Cost& cost=f.spawn.phase[phase];
                record("CORDON_SPIKE_SPAWN name=%s index=%u phase=%u calls=%u ticks=%I64u\n",
                    name,index,phase,cost.calls,cost.ticks);
            }
            const worker_callbacks::Sample& callback=f.callback;
            record("CORDON_WORKER_CALLBACK name=%s index=%u total=%I64u waiting=%I64u position=%u method=%08x measured=%u dropped=%u\n",
                name,index,callback.total,callback.waiting,callback.index,callback.method,callback.measured,callback.dropped);
            const sound_lookup::Frame& sound=f.soundLookup;
            record("CORDON_SPIKE_SOUND_CACHE name=%s index=%u calls=%u hits=%u comparisons=%u indexed=%u fallback=%u mismatches=%u ticks=%I64u\n",
                name,index,sound.calls,sound.hits,sound.comparisons,sound.indexed,sound.fallback,sound.mismatches,sound.ticks);
            const sound_source_trace::Frame& audio=f.audio;
            record("CORDON_SPIKE_SOUND name=%s index=%u calls=%u source_ticks=%I64u open_ticks=%I64u tail_ticks=%I64u worst_ticks=%I64u worst_open=%I64u file=%s\n",
                name,index,audio.calls,audio.total,audio.open,audio.tail,audio.worst,audio.worst_open,audio.name[0]?audio.name:"-");
            const sector_trace::Sample& s=f.sectors;
            record("CORDON_SECTOR_SPIKE name=%s index=%u calls=%u hits=%u invalid=%u ticks=%I64u portal_calls=%u portal_ticks=%I64u world_calls=%u world_ticks=%I64u worst=%I64u worst_hit=%u worst_portal=%I64u worst_world=%I64u point=%08x,%08x,%08x\n",
                name,index,s.calls,s.hits,s.invalid,s.ticks,s.portal.calls,s.portal.ticks,s.world.calls,s.world.ticks,
                s.worst,s.worst_hit,s.worst_portal,s.worst_world,s.point[0],s.point[1],s.point[2]);
            for (unsigned pass=0;pass<R1PassCount;++pass) {
                if (f.r1[pass]) record("CORDON_SPIKE_R1 name=%s index=%u pass=%u ticks=%I64u\n",name,index,pass,f.r1[pass]);
            }
            for (unsigned phase=0;phase<restriction_timing::Count;++phase) {
                const restriction_timing::Timing& item=f.restrictions.timing[phase];
                record("CORDON_SPIKE_RESTRICTION name=%s index=%u phase=%u calls=%I64u ticks=%I64u\n",name,index,phase,item.calls,item.ticks);
            }
        }
    }
};
