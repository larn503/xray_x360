#pragma once

namespace sound_source_trace {
    struct Frame {
        u64 total, open, tail, worst, worst_open;
        u32 calls;
        char name[128];
    };
}

extern "C" void xr_sound_source_trace_enable(bool enabled);
extern "C" void xr_sound_source_trace_take(sound_source_trace::Frame* out);
