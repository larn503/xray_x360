#pragma once
#include "../session/asset_spawn_detail.h"

namespace voice_variants {
    struct Counters {
        u64 linear_probes, linear_hits, linear_ticks;
        u64 range_queries, range_ticks, range_hits, fallback, checked, different;
        u64 collection_queries, collection_hits, collection_search_ticks;
    };
}

extern "C" unsigned xr_voice_variants_mode;
extern "C" void xr_voice_variants_take(voice_variants::Counters* out);
extern "C" void xr_voice_variants_total(voice_variants::Counters* out);
extern "C" void xr_voice_collection_search(u64 start,bool hit);
