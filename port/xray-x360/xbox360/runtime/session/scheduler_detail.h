#ifndef XR_CORDON_SCHEDULER_DETAIL_H
#define XR_CORDON_SCHEDULER_DETAIL_H

namespace scheduler_detail {
enum Phase { Needed, Scale, Update, Name, Events, Prediction, Map, Count };

struct ObjectClass {
    u32 vtable;
    u32 calls;
    u64 ticks;
    u64 longest;
};

enum { MaxClasses = 127 };
struct Window {
    u64 ticks[Count];
    u32 calls[Count];
    u32 visited, rejected, budgetStops, exceptions;
    ObjectClass classes[MaxClasses + 1];
};

extern bool active;
extern Window window;

inline u64 stamp()
{
    if (!active)
        return 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

inline u64 finish(Phase phase, u64 start)
{
    if (!start)
        return 0;
    const u64 elapsed = stamp() - start;
    window.ticks[phase] += elapsed;
    ++window.calls[phase];
    return elapsed;
}

void attribute(u32 vtable, u64 elapsed);
void beginWindow();
const Window& endWindow();
}

#endif
