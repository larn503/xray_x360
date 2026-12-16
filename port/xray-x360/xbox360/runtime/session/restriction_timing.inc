#include "restriction_timing.h"

namespace restriction_timing {
static DWORD owner;
static Snapshot totals;

static u64 clock()
{
    LARGE_INTEGER value;
    QueryPerformanceCounter(&value);
    return value.QuadPart;
}

class Scope {
    const Kind kind;
    const u64 start;
public:
    explicit Scope(Kind value):kind(value),start(owner && owner==GetCurrentThreadId() ? clock() : 0) {}
    ~Scope()
    {
        if (!start) return;
        Timing& row=totals.timing[kind];
        ++row.calls;
        row.ticks+=clock()-start;
    }
    void examined(bool deleted) const
    {
        if (!start) return;
        ++totals.visited;
        if (deleted) ++totals.removed;
    }
private:
    Scope(const Scope&);
    Scope& operator=(const Scope&);
};
}

extern "C" void xr_restriction_trace_begin()
{
    ZeroMemory(&restriction_timing::totals,sizeof(restriction_timing::totals));
    restriction_timing::owner=GetCurrentThreadId();
}

extern "C" void xr_restriction_trace_end()
{
    restriction_timing::owner=0;
}

extern "C" void xr_restriction_trace_sample(restriction_timing::Snapshot* result)
{
    *result=restriction_timing::totals;
}
