#pragma once
#include "stalker-client-trace.h"

namespace client_update_trace {
    struct Frame {
        u64 update_ticks, release_ticks, destroy_ticks, longest_ticks;
        u64 stalker[stalker_client_trace::Count];
        u32 calls, destroy_count;
        u16 object_id;
        char section[64];
    };
}

extern "C" void xr_client_update_measure(bool enabled);
extern "C" void xr_client_update_take(client_update_trace::Frame& out);
