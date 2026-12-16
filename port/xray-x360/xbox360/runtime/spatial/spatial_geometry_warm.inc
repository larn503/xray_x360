// Xbox level-loader integration. Speculation can reclaim a cold bank
// after a zone change, within the separate vertex and index budgets.
namespace {
const unsigned spatial_warm_frame_bytes = 256 * 1024;
const unsigned spatial_warm_frame_uploads = 8;
const unsigned spatial_warm_scan_limit = 256;
const float spatial_history_near_squared = 64.f * 64.f;
unsigned spatial_history_vertex_holds, spatial_history_index_holds;
std::vector<xr_cordon_spatial::Candidate> spatial_warm_work;
unsigned spatial_warm_cursor;
unsigned spatial_warm_vertex_bytes;
unsigned spatial_warm_index_bytes;
unsigned spatial_warm_missed;
float spatial_warm_x, spatial_warm_z;
bool spatial_warm_selected, spatial_warm_enabled;
u32 spatial_warm_last_frame, spatial_warm_frames, spatial_warm_work_frames;
u64 spatial_warm_ticks, spatial_warm_peak_ticks, spatial_warm_slice_ticks;
u32 spatial_warm_yields;
bool spatial_warm_next_index;
unsigned cell_admitted, cell_released, cell_peak_active, cell_retained, cell_shared;

unsigned spatial_warm_zones, spatial_warm_max_vertex_holds, spatial_warm_max_index_holds;
unsigned spatial_warm_peak_frame_bytes, spatial_warm_peak_frame_uploads;

#include "spatial_warm_priority.inc"
#include "spatial_panorama.inc"

void spatial_warm_close()
{
    if (level_cell_inner && spatial_warm_selected)
        Msg("R1_CELL_STREAM admitted=%u released=%u peak_active=%u retention_hits=%u shared_refs=%u bytes=%u",
            cell_admitted, cell_released, cell_peak_active, cell_retained, cell_shared, unsigned(spatial_grid.cell_bytes()));
    cell_admitted = cell_released = cell_peak_active = cell_retained = cell_shared = 0;
    if (spatial_warm_selected) {
        Msg("CORDON_SPATIAL_WARM vertices=%u indices=%u deferred=%u peak_bytes=%u peak_uploads=%u",
            spatial_warm_vertex_bytes, spatial_warm_index_bytes, spatial_warm_missed,
            spatial_warm_peak_frame_bytes, spatial_warm_peak_frame_uploads);
    }
    if (spatial_warm_selected) {
        Msg("CORDON_SPATIAL_RESIDENCY zones=%u vb_holds=%u ib_holds=%u vb_cold=%u ib_cold=%u vb_forced=%u ib_forced=%u vb_prefetch=%u ib_prefetch=%u",
            spatial_warm_zones, spatial_warm_max_vertex_holds, spatial_warm_max_index_holds,
            vertex_residency::spatial_priority_cold, index_residency::spatial_priority_cold,
            vertex_residency::spatial_priority_forced, index_residency::spatial_priority_forced,
            vertex_residency::spatial_priority_prefetch, index_residency::spatial_priority_prefetch);
    }
    if (spatial_warm_enabled) {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        Msg("CORDON_SPATIAL_RENDER frames=%u work_frames=%u ticks=%I64u peak_ticks=%I64u hz=%I64d "
            "slice_ticks=%I64u slice_yields=%u",
            spatial_warm_frames, spatial_warm_work_frames, spatial_warm_ticks,
            spatial_warm_peak_ticks, frequency.QuadPart, spatial_warm_slice_ticks, spatial_warm_yields);
    }
    if (spatial_panorama_mode)
        Msg("CORDON_SPATIAL_PANORAMA large_uploads=%u relocations=%u",
            spatial_panorama_large_uploads, spatial_panorama_relocations);
    if (spatial_warm_selected && strstr(Core.Params, "-r1_prepared_bank_history"))
        Msg("CORDON_SPATIAL_HISTORY zones=%u vb_holds=%u ib_holds=%u vb_saved=%u ib_saved=%u",
            spatial_warm_zones, spatial_history_vertex_holds, spatial_history_index_holds,
            vertex_residency::spatial_priority_history_saved, index_residency::spatial_priority_history_saved);
    spatial_history_vertex_holds = spatial_history_index_holds = 0;
    vertex_residency::spatial_priority_history_saved = index_residency::spatial_priority_history_saved = 0;
    spatial_panorama_mode = false;
    spatial_panorama_pass = spatial_panorama_large_uploads = spatial_panorama_relocations = 0;
    spatial_warm_enabled = false;
    spatial_warm_last_frame = u32(-1);
    spatial_warm_frames = spatial_warm_work_frames = 0;
    spatial_warm_ticks = spatial_warm_peak_ticks = spatial_warm_slice_ticks = 0;
    spatial_warm_yields = 0;
    vertex_residency::spatial_priority.clear();
    index_residency::spatial_priority.clear();
    vertex_residency::spatial_priority_enabled = index_residency::spatial_priority_enabled = false;
    vertex_residency::spatial_priority_reclaim = index_residency::spatial_priority_reclaim = false;
    vertex_residency::spatial_priority_cold = vertex_residency::spatial_priority_forced = 0;
    index_residency::spatial_priority_cold = index_residency::spatial_priority_forced = 0;
    vertex_residency::spatial_priority_prefetch = index_residency::spatial_priority_prefetch = 0;
    spatial_warm_zones = spatial_warm_max_vertex_holds = spatial_warm_max_index_holds = 0;
    std::vector<xr_cordon_spatial::Candidate>().swap(spatial_warm_work);
    spatial_warm_selected = false;
    spatial_warm_next_index = false;
    spatial_warm_peak_frame_bytes = spatial_warm_peak_frame_uploads = 0;
    spatial_warm_cursor = spatial_warm_vertex_bytes = spatial_warm_index_bytes = spatial_warm_missed = 0;
}

void spatial_prepared_read_ahead()
{
    if (!prepared_geometry::batch_begin())
        return;
    const unsigned end = _min(unsigned(spatial_warm_work.size()), spatial_warm_cursor+72);
    for (unsigned i = spatial_warm_cursor; i < end; ++i) {
        const xr_cordon_spatial::Candidate& candidate = spatial_warm_work[i];
        if (candidate.distance_squared > spatial_radii.preload * spatial_radii.preload)
            break;
        const xr_cordon_spatial::Draw& draw = spatial_grid.draw(candidate.draw);
        if (!spatial_panorama_vertex_present(draw.vertices))
            prepared_geometry::batch_offer(prepared_geometry::vertices, draw.vertices.buffer, draw.vertices.first, draw.vertices.count);
        if (!spatial_panorama_index_present(draw.indices))
            prepared_geometry::batch_offer(prepared_geometry::indices, draw.indices.buffer, draw.indices.first, draw.indices.count);
    }
    prepared_geometry::batch_submit();
}

unsigned spatial_warm_vertex(const xr_cordon_spatial::Span& span, unsigned budget, bool inner)
{
    using namespace vertex_residency;
    if (span.buffer >= count)
        return 0;
    const Source& source = sources[span.buffer];
    if (!span.count || span.first > source.count || span.count > source.count - span.first)
        return 0;
    const unsigned bytes = span.count * source.stride;
    if (bytes > budget)
        return 0;
    Location& range = entries[std::make_pair(span.buffer, span.first)];
    if (use_resident(range, source, span.first, span.count))
        return 0;
    u32 bank, offset;
    if (!reserve_range(bytes, source.stride, bank, offset, false, inner) ||
        !upload(source, span.first, span.count, bank, offset, range)) {
        ++spatial_warm_missed;
        return 0;
    }
    range.prepared = true;
    return bytes;
}

unsigned spatial_warm_index(const xr_cordon_spatial::Span& span, unsigned budget, bool inner)
{
    using namespace index_residency;
    if (span.buffer >= sources.size() || !span.count || span.count > budget / 2)
        return 0;
    const Source& source = sources[span.buffer];
    if (span.first > source.count || span.count > source.count - span.first)
        return 0;
    const std::pair<u32, u32> key(span.buffer, span.first);
    const Location& location = locations[key];
    if (location.count >= span.count &&
        (location.bank == bankLimit ||
         (location.bank < active && banks[location.bank].generation == location.generation)))
        return 0;
    IDirect3DIndexBuffer9* buffer = source.identity;
    u32 base = span.first, binding = 0;
    if (!resolve_internal(buffer, span.first, span.count, base, binding, false, inner)) {
        ++spatial_warm_missed;
        return 0;
    }
    return span.count * 2;
}
}

extern "C" void xr_cordon_spatial_render_frame()
{
    if (!spatial_warm_enabled || spatial_warm_last_frame == Device.dwFrame ||
        Device.dwPrecacheFrame || Device.Paused() || !g_pGameLevel || !g_pGameLevel->bReady)
        return;
    CObject* player = g_pGameLevel->CurrentEntity();
    if (!player)
        return;
    spatial_warm_last_frame = Device.dwFrame;
    ++spatial_warm_frames;
    const float x = player->Position().x, z = player->Position().z;
    const float dx = x - spatial_warm_x, dz = z - spatial_warm_z;
    const bool changed = !spatial_warm_selected ||
        dx * dx + dz * dz >= spatial_radii.refresh * spatial_radii.refresh;
    if (!changed && spatial_warm_cursor == spatial_warm_work.size()) {
        prepared_geometry::batch_publish();
        return;
    }
    LARGE_INTEGER begin;
    QueryPerformanceCounter(&begin);
    if (changed) {
        if (!level_cell_inner && spatial_panorama_mode && spatial_warm_selected &&
            dx * dx + dz * dz > spatial_radii.retain * spatial_radii.retain)
            spatial_panorama_reset_banks();
        if (level_cell_inner) {
            spatial_warm_work = spatial_grid.select_cells(x, z, spatial_radii.inner, spatial_radii.preload, spatial_radii.retain);
            const xr_cordon_spatial::CellStats& cells = spatial_grid.cell_stats();
            cell_admitted += cells.admitted;
            cell_released += cells.released;
            cell_retained += cells.retained;
            cell_shared += cells.shared_references;
            cell_peak_active = _max(cell_peak_active, spatial_grid.held_cells());
        } else {
            spatial_warm_work = spatial_grid.select(x, z, spatial_radii.inner, spatial_radii.retain);
        }
        prepared_geometry::batch_zone_changed();
        spatial_warm_cursor = 0;
        spatial_panorama_pass = 0;
        spatial_warm_next_index = false;
        spatial_warm_x = x;
        spatial_warm_z = z;
        spatial_warm_selected = true;
        spatial_reclassify_banks(unsigned(_sqrt(dx*dx + dz*dz)));
        vertex_residency::spatial_priority_enabled = index_residency::spatial_priority_enabled = true;
        vertex_residency::spatial_priority_reclaim = index_residency::spatial_priority_reclaim =
            spatial_warm_zones > 1;
    }
    if (spatial_panorama_mode) {
        vertex_residency::spatial_priority_reclaim = true;
        index_residency::spatial_priority_reclaim = true;
    }
    prepared_geometry::batch_publish();
    unsigned bytes = 0, uploads = 0, scanned = 0;
    bool check_elapsed = true;
    while (spatial_warm_cursor < spatial_warm_work.size() && uploads < spatial_warm_frame_uploads &&
           scanned++ < spatial_warm_scan_limit && bytes < spatial_warm_frame_bytes) {
        // Reads and GPU uploads are synchronous. Yield before starting the next one;
        // a single in-flight operation can still exceed this soft limit.
        if (spatial_warm_slice_ticks && (check_elapsed || (scanned & 15) == 0)) {
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            if (u64(now.QuadPart - begin.QuadPart) >= spatial_warm_slice_ticks) {
                ++spatial_warm_yields;
                break;
            }
        }
        const xr_cordon_spatial::Candidate& candidate = spatial_warm_work[spatial_warm_cursor];
        if (spatial_panorama_mode && !candidate.inside && spatial_panorama_pass < 4) {
            if (!spatial_panorama_inner_ready()) {
                ++spatial_panorama_pass;
                spatial_warm_cursor = 0;
                spatial_warm_next_index = false;
                if (spatial_panorama_pass == 4)
                    spatial_warm_cursor = unsigned(spatial_warm_work.size());
                break;
            }
            spatial_panorama_pass = 4;
        }
        // Hold the previously loaded outer ring for another 16 metres
        // without actively reading new geometry all the way to its edge.
        if (candidate.distance_squared > spatial_radii.preload * spatial_radii.preload) {
            spatial_warm_cursor = unsigned(spatial_warm_work.size());
            break;
        }
        const xr_cordon_spatial::Draw& draw = spatial_grid.draw(candidate.draw);
        const unsigned remaining = spatial_warm_frame_bytes - bytes;
        unsigned loaded = 0;
        if (spatial_warm_next_index) {
            const unsigned required = draw.indices.count * 2;
            if (required <= spatial_warm_frame_bytes && required > remaining)
                break;
            const bool large = spatial_panorama_mode && candidate.inside && required > spatial_warm_frame_bytes;
            if (large && bytes)
                break;
            loaded = spatial_warm_index(draw.indices, large ? _min(required, 2u*1024*1024) : remaining, candidate.inside);
            spatial_warm_index_bytes += loaded;
            ++spatial_warm_cursor;
        } else if (draw.vertices.buffer < vertex_residency::count) {
            const unsigned required = draw.vertices.count * vertex_residency::sources[draw.vertices.buffer].stride;
            if (required <= spatial_warm_frame_bytes && required > remaining)
                break;
            const bool large = spatial_panorama_mode && candidate.inside && required > spatial_warm_frame_bytes;
            if (large && bytes)
                break;
            loaded = spatial_warm_vertex(draw.vertices, large ? _min(required, 2u*1024*1024) : remaining, candidate.inside);
            spatial_warm_vertex_bytes += loaded;
        }
        if (candidate.inside)
            spatial_mark_resident(draw, true, false,
                candidate.distance_squared <= spatial_history_near_squared);
        spatial_warm_next_index = !spatial_warm_next_index;
        spatial_panorama_large_uploads += loaded > spatial_warm_frame_bytes;
        bytes += loaded;
        uploads += loaded != 0;
        check_elapsed = loaded != 0;
    }
    spatial_warm_peak_frame_bytes = _max(spatial_warm_peak_frame_bytes, bytes);
    spatial_warm_peak_frame_uploads = _max(spatial_warm_peak_frame_uploads, uploads);
    if (spatial_panorama_mode)
        spatial_prepared_read_ahead();
    LARGE_INTEGER end;
    QueryPerformanceCounter(&end);
    const u64 ticks = u64(end.QuadPart - begin.QuadPart);
    spatial_warm_ticks += ticks;
    spatial_warm_peak_ticks = _max(spatial_warm_peak_ticks, ticks);
    ++spatial_warm_work_frames;
}

extern "C" void xr_cordon_spatial_cover(float x, float z, u32 window)
{
    if (!spatial_catalog_valid)
        return;
    const SpatialLevelProfile* profile = xr_spatial_level_profile();
    const float radius = profile ? profile->inner : spatial_radii.inner;
    const std::vector<xr_cordon_spatial::Candidate>& selected = spatial_grid.select(x,z,radius,radius);
    std::set<SpatialKey> vertices, indices;
    unsigned vr = 0, ir = 0;
    for (unsigned i = 0; i < selected.size(); ++i) {
        const xr_cordon_spatial::Draw& draw = spatial_grid.draw(selected[i].draw);
        if (vertices.insert(SpatialKey(draw.vertices.buffer,draw.vertices.first)).second &&
            spatial_panorama_vertex_present(draw.vertices))
            ++vr;
        if (indices.insert(SpatialKey(draw.indices.buffer,draw.indices.first)).second &&
            spatial_panorama_index_present(draw.indices))
            ++ir;
    }
    Msg("CORDON_SPATIAL_COVER window=%u panorama=%u vb=%u vb_total=%u ib=%u ib_total=%u",
        window, unsigned(spatial_panorama_mode), vr, unsigned(vertices.size()), ir, unsigned(indices.size()));
}
