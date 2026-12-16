#pragma once

class CTexture;

namespace r1_dds_ahead {
    struct Stats {
        u32 candidates, queued, ready, failed, replaced, misses, stream_hits, full_hits, checked, different;
        u32 stopped, resident_bytes, peak_bytes;
        u64 read_bytes, read_ticks;
    };
}

extern "C" void xr_dds_ahead_config(unsigned mode);
extern "C" bool xr_dds_ahead_start();
extern "C" void xr_dds_ahead_stop();
extern "C" bool xr_dds_ahead_offer(const CTexture& texture, u32 frame);
extern "C" void xr_dds_ahead_stats(r1_dds_ahead::Stats* out);
