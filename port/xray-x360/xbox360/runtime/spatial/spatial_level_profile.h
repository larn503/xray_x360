#pragma once

struct SpatialLevelProfile {
    float scale, fade, inner, preload, retain, refresh;
    unsigned vertex_banks, index_banks;
};

extern const SpatialLevelProfile* xr_spatial_level_profile();
extern void xr_spatial_fog_range(float& near_distance, float& far_distance);
