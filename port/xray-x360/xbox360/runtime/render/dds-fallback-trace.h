#pragma once
#include "dds-open-breakdown.h"

namespace dds_fallback_trace {
    enum Reason { Ineligible, Small, Terrain, Open, Header, Layout };
    enum { Capacity = 96 };

    struct Sample {
        string_path name;
        u64 ticks;
        dds_open_breakdown::Cost open;
        u32 frame, bytes, stored, archive, read_ok;
        Reason reason;
    };

    inline const char* label(Reason reason)
    {
        static const char* const labels[] = {"ineligible", "small", "terrain", "open", "header", "layout"};
        return labels[reason];
    }

    extern "C" void begin(bool active);
    extern "C" const Sample* finish(u32& count, u32& total);
}
