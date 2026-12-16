// Included by the Xbox level geometry owner after the native OGF readers.
#include "spatial_geometry_grid.h"

namespace {
struct SpatialRadii {
    float inner, preload, retain, refresh;
};
SpatialRadii spatial_radii = {96.f, 112.f, 128.f, 8.f};
xr_cordon_spatial::Grid spatial_grid;
bool spatial_catalog_active;
bool spatial_catalog_valid;
unsigned spatial_catalog_visuals;
typedef std::pair<u32,u32> SpatialKey;
typedef xr_map<SpatialKey,u32> SpatialRanges;
SpatialRanges spatial_index_ranges;

void spatial_catalog_close()
{
    spatial_grid.clear();
    spatial_index_ranges.clear();
    spatial_catalog_active = spatial_catalog_valid = false;
    spatial_catalog_visuals = 0;
}

void spatial_catalog_add(IReader& visual, const xr_ogf_header_fields& header)
{
    if (!spatial_catalog_valid || header.type == MT_HIERRARHY || header.type == MT_LOD)
        return;
    xr_ogf_geometry_fields range;
    if (!xr_ogf_read_geometry_le(visual, &range)) {
        spatial_catalog_valid = false;
        return;
    }
    const xr_cordon_spatial::Draw entry = {
        header.minimum[0], header.minimum[2], header.maximum[0], header.maximum[2],
        {range.vertex_buffer, range.vertex_base, range.vertex_count},
        {range.index_buffer, range.index_base, range.index_count},
    };
    spatial_catalog_valid = spatial_grid.add(entry);
    if (spatial_catalog_valid) {
        ++spatial_catalog_visuals;
        if (spatial_panorama_mode) {
            const SpatialKey key(entry.indices.buffer, entry.indices.first);
            const std::pair<SpatialRanges::iterator,bool> added = spatial_index_ranges.insert(
                std::make_pair(key, entry.indices.count));
            if (!added.second && added.first->second != entry.indices.count)
                spatial_catalog_valid = false;
        }
    }
}

void spatial_catalog_finish()
{
    if (!spatial_catalog_active)
        return;
    spatial_catalog_valid = spatial_catalog_valid && spatial_grid.build();
    Msg("CORDON_SPATIAL_CATALOG valid=%u visuals=%u bytes=%u",
        unsigned(spatial_catalog_valid), spatial_catalog_visuals, unsigned(spatial_grid.allocated_bytes()));
    if (!spatial_catalog_valid)
        spatial_catalog_close();
}
}

extern "C" void xr_cordon_spatial_scene_query(float x, float z)
{
    if (!spatial_catalog_valid)
        return;
    const std::vector<xr_cordon_spatial::Candidate>& candidates = spatial_grid.select(x, z, spatial_radii.inner, spatial_radii.retain);
    unsigned nearest = 0;
    while (nearest < candidates.size() && candidates[nearest].inside)
        ++nearest;
    Msg("CORDON_SPATIAL_QUERY x=%.4f z=%.4f inner=%u outer=%u", x, z, nearest, unsigned(candidates.size()));
}

static bool spatial_panorama_index_base(u32 buffer, u32 first, u32 count, u32& base)
{
    SpatialRanges::const_iterator range = spatial_index_ranges.upper_bound(SpatialKey(buffer,first));
    if (range == spatial_index_ranges.begin())
        return false;
    --range;
    if (range->first.first != buffer)
        return false;
    const u32 offset = first - range->first.second;
    if (!offset || offset > range->second || count > range->second - offset)
        return false;
    base = range->first.second;
    return true;
}
