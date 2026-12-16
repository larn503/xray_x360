#include "worker_callbacks.h"

namespace worker_callbacks {
namespace {
    enum { Capacity=32 };
    struct Callback {
        u64 first, last;
        u32 index, method;
    };
    struct Frame {
        Callback recorded[Capacity];
        u32 count, measured, dropped;
    };

    struct Memento : fastdelegate::DelegateMemento {
        explicit Memento(const fastdelegate::DelegateMemento& value) : fastdelegate::DelegateMemento(value) {}

        u32 address() const
        {
            static_assert(sizeof(GenericMemFuncType)==sizeof(u32),"Expected a normalized Xenon member pointer");
            u32 code;
            CopyMemory(&code,&m_pFunction,sizeof(code));
            return code;
        }
    };

    volatile LONG active;
    u64 minimum_ticks;
    Sample previous;

    void record(Frame& frame,u32 index,u32 method,u64 first,u64 last)
    {
        ++frame.measured;
        if (last-first<minimum_ticks) return;
        if (frame.count==Capacity) {
            ++frame.dropped;
            return;
        }
        Callback& entry=frame.recorded[frame.count++];
        entry.first=first;
        entry.last=last;
        entry.index=index;
        entry.method=method;
    }

    void collect(const Frame& frame,u64 waiting,u64 joined)
    {
        ZeroMemory(&previous,sizeof(previous));
        previous.measured=frame.measured;
        previous.dropped=frame.dropped;
        for (u32 i=0;i<frame.count;++i) {
            const Callback& entry=frame.recorded[i];
            const u64 first=entry.first>waiting ? entry.first : waiting;
            const u64 last=entry.last<joined ? entry.last : joined;
            const u64 intersection=last>first ? last-first : 0;
            const u64 elapsed=entry.last-entry.first;
            if (intersection<previous.waiting || (intersection==previous.waiting && elapsed<=previous.total)) continue;
            previous.total=elapsed;
            previous.waiting=intersection;
            previous.index=entry.index;
            previous.method=entry.method;
        }
    }
}
}

extern "C" void xr_worker_callbacks_enable(bool enabled)
{
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    worker_callbacks::minimum_ticks=hz.QuadPart/1000;
    InterlockedExchange(&worker_callbacks::active,enabled ? 1 : 0);
}

extern "C" void xr_worker_callbacks_take(worker_callbacks::Sample* sample)
{
    *sample=worker_callbacks::previous;
}
