#include "stdafx.h"

#ifdef _XBOX
XRCORE_API Fmatrix Fidentity;
XRCORE_API Dmatrix Didentity;
XRCORE_API CRandom Random;

void _initialize_cpu()
{
    const u64 counter = CPU::QPC();
    Fidentity.identity();
    Didentity.identity();
    Random.seed(static_cast<s32>(counter));
    pvInitializeStatics();
    _initialize_cpu_thread();
    Msg("CPU Xbox QPC frequency=%I64u", CPU::qpc_freq);
}

namespace CPU
{
    // CLK is a compatibility timebase, not a fabricated CPU-cycle frequency.
    XRCORE_API u64 clk_per_second = 0;
    XRCORE_API u64 clk_per_milisec = 0;
    XRCORE_API u64 clk_per_microsec = 0;
    XRCORE_API u64 clk_overhead = 0; // No native overhead calibration performed.
    XRCORE_API float clk_to_seconds = 0;
    XRCORE_API float clk_to_milisec = 0;
    XRCORE_API float clk_to_microsec = 0;
    XRCORE_API u32 qpc_counter = 0;
    XRCORE_API u64 qpc_freq = 0;
    XRCORE_API u64 qpc_overhead = 0;

    XRCORE_API u64 QPC()
    {
        // The locator can start a timer before full xrCore initialization.
        if (!qpc_freq) {
            LARGE_INTEGER frequency;
            if (!QueryPerformanceFrequency(&frequency) || frequency.QuadPart <= 0)
                abort();
            clk_per_second = static_cast<u64>(frequency.QuadPart);
            clk_per_milisec = clk_per_second / 1000;
            clk_per_microsec = clk_per_second / 1000000;
            clk_to_seconds = float(1.0 / double(clk_per_second));
            clk_to_milisec = float(1000.0 / double(clk_per_second));
            clk_to_microsec = float(1000000.0 / double(clk_per_second));
            qpc_freq = clk_per_second;
        }
        LARGE_INTEGER counter;
        if (!QueryPerformanceCounter(&counter))
            abort();
        ++qpc_counter;
        return static_cast<u64>(counter.QuadPart);
    }
}

namespace FPU
{
    // Xenon has no x87 precision-control word; C++ float/double types retain
    // their declared precision without changing a thread-local x87 mode.
    XRCORE_API void m24r() {}
    XRCORE_API void m64r() {}
}

// The PC implementation configures x87/SSE state and uses a debugger-only
// exception to name threads. Neither operation applies to Xenon.
XRCORE_API void _initialize_cpu_thread() {}
XRCORE_API void thread_name(const char* name) { (void)name; }

namespace
{
    struct thread_startup
    {
        thread_t* entry;
        void* args;
    };

    DWORD WINAPI thread_entry_xbox(LPVOID context)
    {
        thread_startup* startup = static_cast<thread_startup*>(context);
        thread_t* entry = startup->entry;
        void* args = startup->args;
        xr_delete(startup);
        _initialize_cpu_thread();
        entry(args);
        return 0;
    }
}

XRCORE_API void thread_spawn(thread_t* entry, const char* name, unsigned stack, void* arglist)
{
    if (!entry)
        abort();
    thread_startup* startup = xr_new<thread_startup>();
    startup->entry = entry;
    startup->args = arglist;
    thread_name(name);
    HANDLE thread = CreateThread(NULL, stack, thread_entry_xbox, startup, 0, NULL);
    if (!thread) {
        xr_delete(startup);
        abort();
    }
    CloseHandle(thread);
}
#endif
