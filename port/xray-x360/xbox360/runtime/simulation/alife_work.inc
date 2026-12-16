#include "alife_work.h"

namespace alife_work {
namespace {
    volatile LONG enabled;
    volatile LONG switch_thread;
    bool budget_in_seconds;
    u64 budget_us;
    Frame frame;

    u64 tick()
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return now.QuadPart;
    }

    float budget(float value)
    {
        const float seconds=budget_in_seconds ? value*0.000001f : value;
        budget_us=seconds>0.f ? u64(double(seconds)*1000000.0+0.5) : 0;
        return seconds;
    }
}
}

extern "C" void xr_alife_switch_budget(bool seconds) { alife_work::budget_in_seconds=seconds; }
extern "C" u64 xr_alife_switch_budget_us() { return alife_work::budget_us; }

extern "C" void xr_alife_measure_enable(bool enabled)
{
    InterlockedExchange(&alife_work::enabled,enabled ? 1 : 0);
    ZeroMemory(&alife_work::frame,sizeof(alife_work::frame));
}

extern "C" void xr_alife_measure_take(alife_work::Frame* out)
{
    *out=alife_work::frame;
    ZeroMemory(&alife_work::frame,sizeof(alife_work::frame));
}

extern "C" void xr_alife_measure_transition(bool online)
{
    const DWORD owner=DWORD(InterlockedCompareExchange(&alife_work::switch_thread,0,0));
    if (!owner || GetCurrentThreadId()!=owner) return;
    if (online) ++alife_work::frame.online;
    else ++alife_work::frame.offline;
}
