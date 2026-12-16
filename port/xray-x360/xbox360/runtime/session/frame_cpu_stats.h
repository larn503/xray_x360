#ifndef XR_CORDON_FRAME_CPU_STATS_H
#define XR_CORDON_FRAME_CPU_STATS_H

namespace cordon_cpu {
enum Counter {
    LevelCalls, LevelTotal, Setup, Receive, Events, Objects, Script, Commanders, LevelTail,
    SchedulerCalls, SchedulerTotal, SchedulerBookkeeping, SchedulerRealtime, SchedulerNormal,
    NetCalls, NetTotal, NetOther, ClientSend, ServerUpdate, LuaGcCalls, LuaGc, Count
};

extern bool enabled;
extern u64 totals[Count];

// Main-thread callbacks and the device worker record disjoint counters.
// A Lua GC step runs on either thread under the existing frame handoff.
// The route samples at the start of FrameMove, after the previous join.
class Scope {
    const bool active;
    const Counter calls, total;
    Counter phase;
    u64 since, start;

    static u64 now()
    {
        LARGE_INTEGER time;
        QueryPerformanceCounter(&time);
        return time.QuadPart;
    }

public:
    Scope(Counter callCount, Counter elapsed, Counter first)
        : active(enabled), calls(callCount), total(elapsed), phase(first),
          since(active ? now() : 0), start(since)
    {}

    void next(Counter nextPhase)
    {
        if (active) {
            const u64 time = now();
            totals[phase] += time - since;
            since = time;
            phase = nextPhase;
        }
    }

    ~Scope()
    {
        if (active) {
            const u64 time = now();
            ++totals[calls];
            if (phase != total)
                totals[phase] += time - since;
            totals[total] += time - start;
        }
    }
};
}

extern "C" void xr_cordon_cpu_profile_enable();
extern "C" void xr_cordon_cpu_profile_sample(u64* out);

#endif
