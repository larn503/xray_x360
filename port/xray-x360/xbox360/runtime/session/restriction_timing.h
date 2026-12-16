#pragma once

namespace restriction_timing {
enum Kind { Add, Remove, Restrict, Merge, Lookup, Build, Sweep, Count };
struct Timing { u64 ticks, calls; };
struct Snapshot {
    Timing timing[Count];
    u64 visited, removed;
};
}

extern "C" void xr_restriction_trace_begin();
extern "C" void xr_restriction_trace_end();
extern "C" void xr_restriction_trace_sample(restriction_timing::Snapshot* result);
