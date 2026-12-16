#include "scheduler_detail.h"

namespace scheduler_detail {
bool active;
Window window;

void beginWindow()
{
    ZeroMemory(&window, sizeof(window));
    active = true;
}

const Window& endWindow()
{
    active = false;
    return window;
}

void attribute(u32 vtable, u64 elapsed)
{
    if (!active)
        return;
    const unsigned bucket = (vtable >> 4) % MaxClasses;
    unsigned index = bucket;
    do {
        ObjectClass& entry = window.classes[index];
        if (entry.vtable == 0 || entry.vtable == vtable) {
            entry.vtable = vtable;
            break;
        }
        index = (index + 1) % MaxClasses;
    } while (index != bucket);
    ObjectClass& candidate = window.classes[index];
    ObjectClass& entry = candidate.vtable == vtable ? candidate : window.classes[MaxClasses];
    ++entry.calls;
    entry.ticks += elapsed;
    if (elapsed > entry.longest)
        entry.longest = elapsed;
}
}
