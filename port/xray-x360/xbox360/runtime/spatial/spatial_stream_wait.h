#pragma once

namespace spatial_stream {
    enum Counter { VertexWraps, VertexWait, IndexWraps, IndexWait, Count };
    extern bool rolling;
}

extern "C" void xr_spatial_stream_capacity(bool larger);
extern "C" void xr_spatial_stream_sample(u64* out);
extern "C" void xr_spatial_stream_roll(bool enabled);
