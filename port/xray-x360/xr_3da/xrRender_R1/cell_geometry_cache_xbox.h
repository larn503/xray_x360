#pragma once

#include "cell_geometry_binding_xbox.h"
#include "cell_dynamic_visibility_xbox.h"
#include "../../xbox360/runtime/render/cell-visual-lookup.h"
#include "../../xbox360/runtime/render/cell-shader-pair.h"
#include "cell_geometry_profile_xbox.h"
#include <algorithm>
#include <map>
#include <vector>

// XCEL stores native vertex data, little-endian 16-bit GPU indices, and a
// native-endian directory. Tree vertices retain the original local space.
namespace r1_cell_cache {

struct Header {
    u32 magic, version, size, cells, visuals, fragments, directory_crc;
    u32 level_crc, geometry_crc, side, ranges;
};
struct CellRecord {
    s32 x, z;
    u32 indices;
};
struct RangeRecord {
    u32 offset, vb_bytes, ib_bytes, lod_bytes, vb_crc, ib_crc, lod_crc;
    u32 bytes() const { return vb_bytes + ib_bytes + lod_bytes; }
};
struct FragmentRecord {
    u32 visual, cell, first_index, triangles, lod_offset, first_triangle;
};
struct MeshRecord {
    u32 vertices, indices, vertex_base, vertex_count, index_base, index_count, stride;
};
struct ResidentRange {
    IDirect3DVertexBuffer9* vb;
    IDirect3DIndexBuffer9* ib;
    std::vector<u32> lod;
    std::vector<u32> bindings;
    u32 active, retained;
    ResidentRange() : vb(0), ib(0), active(0), retained(0) {}
    bool loaded() const { return vb != NULL || ib != NULL; }
};
struct CellState {
    std::vector<u32> ranges;
    bool active, present;
    float changed_at, from_opacity, coverage;
    u32 coverage_frame;
    CellState() : active(false), present(false), changed_at(0.f), from_opacity(0.f), coverage(0.f), coverage_frame(u32(-1)) {}
};

static const u32 absent = u32(-1);
static const u32 version = 4;
static const u32 max_cells = 32768, max_visuals = 65536, max_fragments = 262144, max_ranges = 131072;
static u32 side = 24;
static float load_radius, visible_radius, edge_width, appear;
static float player_x, player_z, visual_time;
static u32 visual_frame = u32(-1), shader_fades, unsupported_fades, distance_fades, appear_fades;
static HANDLE file = INVALID_HANDLE_VALUE;
static std::vector<CellRecord> cells;
static std::vector<FragmentRecord> fragments;
static std::vector<MeshRecord> meshes;
static std::vector<RangeRecord> ranges;
static std::vector<CellState> state;
static std::vector<u32> candidate_cells, active_cells, next_cells, load_cells, next_load_cells;
static std::vector<ResidentRange> residents;
static std::vector<ref_geom> bindings;
static std::vector<u32> visual_starts;
static std::map<const IRender_Visual*, u32> visual_ids;
#include "../../xbox360/runtime/render/cell-visual-lookup.inc"
static IDirect3DPixelShader9* green_shader;
static u32 retention_limit = 12 * 1024 * 1024;
static float search_x, search_z;
static bool has_center, frozen;
static u32 loads, reuses, evictions, updates, active_draws, green_draws;
static u64 bytes_read;

static bool read_bytes(void* dest, u32 bytes)
{
    DWORD count = 0;
    return !bytes || (ReadFile(file,dest,bytes,&count,NULL) && count == bytes);
}

static bool seek(u32 offset)
{
    return SetFilePointer(file,LONG(offset),NULL,FILE_BEGIN) == offset;
}

static bool create_green_shader()
{
    const char code[] = "float4 main():COLOR0{return float4(.07,1,.10,.48);}";
    ID3DXBuffer* program = 0;
    HRESULT hr = D3DXCompileShader(code,sizeof(code)-1,NULL,NULL,"main","ps_3_0",0,&program,NULL,NULL);
    if (SUCCEEDED(hr))
        hr = HW.pDevice->CreatePixelShader((const DWORD*)program->GetBufferPointer(),&green_shader);
    _RELEASE(program);
    return SUCCEEDED(hr);
}

static bool directory_valid(const Header& h, u32 offset)
{
    for (u32 i = 0; i < ranges.size(); ++i) {
        const RangeRecord& r = ranges[i];
        if (r.offset != offset || (!r.vb_bytes && !r.ib_bytes) ||
            (r.vb_bytes && (r.ib_bytes || r.lod_bytes)) || r.ib_bytes % 2 || r.lod_bytes % 4 ||
            u64(offset)+r.vb_bytes+r.ib_bytes+r.lod_bytes > h.size) return false;
        offset += r.bytes();
    }
    if (offset != h.size) return false;

    for (u32 i = 0; i < cells.size(); ++i) {
        const CellRecord& c = cells[i];
        if (c.x < -32767 || c.x > 32767 || c.z < -32767 || c.z > 32767 ||
            (c.indices != absent && (c.indices >= ranges.size() || !ranges[c.indices].ib_bytes)) ||
            (i && (c.x < cells[i-1].x || (c.x == cells[i-1].x && c.z <= cells[i-1].z)))) return false;
    }
    for (u32 i = 0; i < meshes.size(); ++i) {
        const MeshRecord& m = meshes[i];
        if (m.vertices == absent) {
            if (m.indices != absent || m.vertex_base || m.vertex_count || m.index_base || m.index_count || m.stride) return false;
            continue;
        }
        if (m.vertices >= ranges.size() || !m.vertex_count || m.vertex_count > 65536 || !m.stride || m.stride > 256 ||
            u64(m.vertex_base)+m.vertex_count > ranges[m.vertices].vb_bytes/m.stride ||
            !m.index_count || m.index_count % 3 || m.index_count/3 > 0x1000000) return false;
        if (m.indices == absent) {
            if (m.index_base) return false;
        } else if (m.indices >= ranges.size() || ranges[m.indices].lod_bytes ||
            u64(m.index_base)+m.index_count > ranges[m.indices].ib_bytes/2) return false;
    }
    for (u32 i = 0; i < fragments.size(); ++i) {
        const FragmentRecord& f = fragments[i];
        if (f.cell >= cells.size() || f.visual >= meshes.size() ||
            (i && f.visual < fragments[i-1].visual)) return false;
        const MeshRecord& m = meshes[f.visual];
        if (m.vertices == absent) return false;
        if (m.indices != absent) {
            if (f.triangles || f.first_index || f.first_triangle || f.lod_offset != absent) return false;
            continue;
        }
        const u32 index = cells[f.cell].indices;
        if (index == absent) return false;
        const RangeRecord& r = ranges[index];
        if (!f.triangles || u64(f.first_index)+3*u64(f.triangles) > r.ib_bytes/2 ||
            u64(f.first_triangle)+f.triangles > m.index_count/3 ||
            (f.lod_offset != absent && u64(f.lod_offset)+f.triangles > r.lod_bytes/4)) return false;
    }
    return true;
}

static void index_directory()
{
    state.resize(cells.size());
    residents.resize(ranges.size());
    bindings.resize(fragments.size());
    visual_starts.resize(meshes.size()+1,fragments.size());
    u32 visual = 0;
    for (u32 i = 0; i < fragments.size(); ++i) {
        const FragmentRecord& f = fragments[i];
        const MeshRecord& m = meshes[f.visual];
        const bool tree = m.indices != absent;
        const u32 index = tree ? m.indices : cells[f.cell].indices;
        state[f.cell].ranges.push_back(m.vertices);
        state[f.cell].ranges.push_back(index);
        if (!tree || visual <= f.visual) {
            residents[m.vertices].bindings.push_back(i);
            residents[index].bindings.push_back(i);
        }
        while (visual <= f.visual) visual_starts[visual++] = i;
    }
    for (u32 i = 0; i < state.size(); ++i) {
        std::vector<u32>& refs = state[i].ranges;
        std::sort(refs.begin(),refs.end());
        refs.erase(std::unique(refs.begin(),refs.end()),refs.end());
    }
}

static float distance_squared(const CellRecord&,float,float);
#include "../../xbox360/runtime/render/cell-dds-ahead.inc"

static bool open(const char* path, const CellProfile& profile, u32 level_crc, u32 geometry_crc)
{
    file = CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (file == INVALID_HANDLE_VALUE) { Msg("XCEL_FAILURE open path=%s error=%u",path,GetLastError()); return false; }
    Header h;
    DWORD high = 0;
    const DWORD size = GetFileSize(file,&high);
    if (high || !read_bytes(&h,sizeof(h)) || h.size != size || h.size > 512*1024*1024 ||
        h.magic != 0x5843454c || h.side != profile.side ||
        !h.cells || h.cells > max_cells || !h.visuals || h.visuals > max_visuals ||
        !h.fragments || h.fragments > max_fragments || !h.ranges || h.ranges > max_ranges) {
        Msg("XCEL_FAILURE header");
        return false;
    }
    if (h.version != version) {
        Msg("XCEL_REBUILD version=%u expected=%u",h.version,version);
        return false;
    }
    if (h.level_crc != level_crc || h.geometry_crc != geometry_crc) {
        Msg("XCEL_FAILURE source_identity level=%08x geometry=%08x",h.level_crc,h.geometry_crc);
        return false;
    }
    const u32 cell_bytes = h.cells*sizeof(CellRecord);
    const u32 fragment_bytes = h.fragments*sizeof(FragmentRecord);
    const u32 mesh_bytes = h.visuals*sizeof(MeshRecord);
    const u32 range_bytes = h.ranges*sizeof(RangeRecord);
    std::vector<BYTE> directory(cell_bytes+fragment_bytes+mesh_bytes+range_bytes);
    if (!read_bytes(&directory[0],directory.size()) || crc32(&directory[0],directory.size()) != h.directory_crc) {
        Msg("XCEL_FAILURE directory");
        return false;
    }
    cells.resize(h.cells);
    fragments.resize(h.fragments);
    meshes.resize(h.visuals);
    ranges.resize(h.ranges);
    memcpy(&cells[0],&directory[0],cell_bytes);
    memcpy(&fragments[0],&directory[cell_bytes],fragment_bytes);
    memcpy(&meshes[0],&directory[cell_bytes+fragment_bytes],mesh_bytes);
    memcpy(&ranges[0],&directory[cell_bytes+fragment_bytes+mesh_bytes],range_bytes);
    if (!directory_valid(h,sizeof(h)+directory.size())) {
        Msg("XCEL_FAILURE shared_directory");
        return false;
    }
    index_directory();
    begin_visual_lookup();
    side = profile.side;
    retention_limit = profile.history_mib * 1024 * 1024;
    load_radius = profile.load_radius;
    visible_radius = profile.visible_radius;
    xr_cell_dynamic::area.radius = profile.radial_fog && !profile.diagnostic ? visible_radius : 0.f;
    xr_cell_dynamic::area.fog_end = profile.fog_end;
    xr_cell_dynamic::area.centered = false;
    edge_width = profile.diagnostic ? 0.f : profile.cell_fade;
    appear = profile.diagnostic ? 0.f : profile.appear;
    if (profile.diagnostic && !create_green_shader()) return false;
    Msg("XCEL_OPEN cells=%u visuals=%u fragments=%u disk_bytes=%u radius=%.2f visible=%.2f retained_limit=%u diagnostic=%u",
        h.cells,h.visuals,h.fragments,h.size,load_radius,visible_radius,retention_limit,unsigned(profile.diagnostic));
    Msg("XCEL_SHARED version=%u ranges=%u",h.version,h.ranges);
    Msg("XCEL_TRANSITION edge=%.2f in=%.3f out=0.000",edge_width,appear);
    index_cell_textures();
    return true;
}

static bool register_visual(const IRender_Visual* visual, u32 id, bool drawable)
{
    if (id+1 >= visual_starts.size()) return false;
    const bool packed = visual_starts[id] != visual_starts[id+1];
    if (packed) {
        insert_visual_lookup(visual,id);
        if (dds_ahead_active) dds_visuals[id] = visual;
    }
    return packed == drawable;
}

// The renderer reads ranges in directory order. Keep the staging bytes in
// cached CPU memory: reading back a WRITEONLY D3D lock for CRC is costly.
__declspec(align(128)) static u8 payload_buffer[256 * 1024];

// Reflected IEEE CRC-32, slicing by four. Byte assembly keeps the on-disk
// order independent of Xenon endianness and the alignment of each range.
static u32 payload_crc(u32 crc, const u8* p, u32 n)
{
    static u32 table[4][256];
    static bool ready = false;
    if (!ready) {
        for (u32 i = 0; i != 256; ++i) {
            u32 v = i;
            for (u32 k = 0; k != 4; ++k) {
                for (u32 bit = 0; bit != 8; ++bit)
                    v = (v >> 1) ^ ((v & 1) ? 0xedb88320u : 0);
                table[k][i] = v;
            }
        }
        ready = true;
    }
    while (n >= 4) {
        crc ^= u32(p[0]) | (u32(p[1]) << 8) | (u32(p[2]) << 16) | (u32(p[3]) << 24);
        crc = table[3][crc & 255] ^ table[2][(crc >> 8) & 255] ^
              table[1][(crc >> 16) & 255] ^ table[0][crc >> 24];
        p += 4;
        n -= 4;
    }
    while (n--) crc = (crc >> 8) ^ table[0][(crc ^ *p++) & 255];
    return crc;
}

static bool needs_range(u32 id, u32 pass)
{
    const ResidentRange& r = residents[id];
    return !r.loaded() && (pass == 0 ? r.active != 0 : !r.active && r.retained);
}

// One synchronous reader per update pass. The validated directory is
// contiguous and bounded by the file size. Never carry data across updates.
struct PayloadReader {
    u32 start, end, pos, limit;
    PayloadReader() : start(0), end(0), pos(0), limit(0) {}

    bool begin(u32 id, u32 pass)
    {
        const RangeRecord& c = ranges[id];
        pos = c.offset;
        limit = pos + c.bytes();
        if (pos >= start && limit <= end) return true;
        start = end = pos;
        // Bridge only small gaps, with at most 1/8 of the window wasted.
        // Skipped ranges are never uploaded or marked resident.
        u32 gaps = 0;
        for (u32 j = id + 1; j < ranges.size(); ++j) {
            const RangeRecord& next = ranges[j];
            const u32 last = next.offset + next.bytes();
            const u32 gap = next.offset - limit;
            if (last - pos > sizeof(payload_buffer) || gap > 8192) break;
            if (!needs_range(j,pass)) continue;
            if (gaps + gap > (last - pos) / 8) break;
            gaps += gap;
            limit = last;
        }
        if (!seek(pos)) return false;
        return true;
    }

    bool copy_checked(void* dest, u32 bytes, u32 expected)
    {
        u32 crc = 0xffffffffu;
        u8* out = static_cast<u8*>(dest);
        if (pos > limit || bytes > limit - pos) return false;
        while (bytes) {
            if (pos == end) {
                start = pos;
                const u32 size = _min(limit - pos, u32(sizeof(payload_buffer)));
                if (!read_bytes(payload_buffer,size)) return false;
                end += size;
            }
            const u32 n = _min(end - pos,bytes);
            const u8* src = payload_buffer + (pos - start);
            crc = payload_crc(crc,src,n);
            memcpy(out,src,n);
            pos += n;
            out += n;
            bytes -= n;
        }
        return (crc ^ 0xffffffffu) == expected;
    }
};

enum LoadStatus { load_ok, load_allocation_failed, load_invalid };

static LoadStatus read_vb(PayloadReader& reader, const RangeRecord& c, IDirect3DVertexBuffer9*& vb)
{
    if (FAILED(HW.pDevice->CreateVertexBuffer(c.vb_bytes,D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&vb,NULL)))
        return load_allocation_failed;
    void* dest = 0;
    if (FAILED(vb->Lock(0,0,&dest,0))) return load_invalid;
    const bool valid = reader.copy_checked(dest,c.vb_bytes,c.vb_crc);
    return SUCCEEDED(vb->Unlock()) && valid ? load_ok : load_invalid;
}

static LoadStatus read_ib(PayloadReader& reader, const RangeRecord& c, IDirect3DIndexBuffer9*& ib)
{
    if (FAILED(HW.pDevice->CreateIndexBuffer(c.ib_bytes,D3DUSAGE_WRITEONLY,D3DFMT_LE_INDEX16,D3DPOOL_MANAGED,&ib,NULL)))
        return load_allocation_failed;
    void* dest = 0;
    if (FAILED(ib->Lock(0,0,&dest,0))) return load_invalid;
    const bool valid = reader.copy_checked(dest,c.ib_bytes,c.ib_crc);
    return SUCCEEDED(ib->Unlock()) && valid ? load_ok : load_invalid;
}

static bool read_lod(PayloadReader& reader, const RangeRecord& c, ResidentRange& r)
{
    if (!c.lod_bytes) return true;
    r.lod.resize(c.lod_bytes/4);
    if (!reader.copy_checked(&r.lod[0],c.lod_bytes,c.lod_crc)) return false;
    for (u32 j = 0; j < r.bindings.size(); ++j) {
        const FragmentRecord& f = fragments[r.bindings[j]];
        if (f.lod_offset == absent) continue;
        const u32* ord = &r.lod[f.lod_offset];
        if (ord[0] != f.first_triangle || ord[f.triangles-1] >= meshes[f.visual].index_count/3) return false;
        for (u32 k = 1; k < f.triangles; ++k) if (ord[k-1] >= ord[k]) return false;
    }
    return true;
}

static LoadStatus load(u32 id, u32 pass, PayloadReader& reader)
{
    const RangeRecord& c = ranges[id];
    ResidentRange& r = residents[id];
    if (!reader.begin(id,pass)) return load_invalid;
    LoadStatus status = c.vb_bytes ? read_vb(reader,c,r.vb) : read_ib(reader,c,r.ib);
    if (status == load_ok && !read_lod(reader,c,r)) status = load_invalid;
    if (status == load_ok) {
        ++loads;
        bytes_read += c.bytes();
        return load_ok;
    }
    _RELEASE(r.ib);
    _RELEASE(r.vb);
    std::vector<u32>().swap(r.lod);
    return status;
}

static void unload(u32 id)
{
    ResidentRange& r = residents[id];
    if (!r.loaded()) return;
    if (r.vb) r.vb->BlockUntilNotBusy();
    if (r.ib) r.ib->BlockUntilNotBusy();
    for (u32 j = 0; j < r.bindings.size(); ++j) bindings[r.bindings[j]].destroy();
    _RELEASE(r.ib);
    _RELEASE(r.vb);
    std::vector<u32>().swap(r.lod);
}

static float distance_squared(const CellRecord& c, float x, float z)
{
    const float dx = _max(0.f,_abs(x-(float(c.x)+.5f)*side)-.5f*side);
    const float dz = _max(0.f,_abs(z-(float(c.z)+.5f)*side)-.5f*side);
    return dx*dx+dz*dz;
}

static float eased(float value)
{
    const float t = clampr(value,0.f,1.f);
    return t*t*(3.f-2.f*t);
}

static float time_opacity(const CellState& cell)
{
    const float t = appear > 0.f ? eased((visual_time-cell.changed_at)/appear) : 1.f;
    return cell.from_opacity+(1.f-cell.from_opacity)*t;
}

static float cell_coverage(u32 id)
{
    CellState& cell = state[id];
    if (!cell.present) return 0.f;
    if (green_shader) return 1.f;
    if (!cell.active) return 0.f;
    if (cell.coverage_frame == Device.dwFrame) return cell.coverage;
    cell.coverage_frame = Device.dwFrame;
    const float time = time_opacity(cell);
    float distance = 1.f;
    if (edge_width > 0.f) {
        const float d2 = distance_squared(cells[id],player_x,player_z);
        if (d2 >= _sqr(visible_radius)) distance = 0.f;
        else if (d2 > _sqr(visible_radius-edge_width)) distance = eased((visible_radius-_sqrt(d2))/edge_width);
    }
    if (distance > 0.f && distance < 1.f) ++distance_fades;
    if (time > 0.f && time < 1.f) ++appear_fades;
    cell.coverage = time*distance;
    return cell.coverage;
}

static bool evict_farthest(u32& retained)
{
    u32 farthest = u32(-1);
    float dist = -1;
    for (u32 i = 0; i < cells.size(); ++i) {
        if (state[i].active || !state[i].present) continue;
        const float candidate = distance_squared(cells[i],player_x,player_z);
        if (candidate > dist) { farthest = i; dist = candidate; }
    }
    if (farthest == absent) return false;
    CellState& cell = state[farthest];
    cell.present = false;
    for (u32 j = 0; j < cell.ranges.size(); ++j) {
        const u32 id = cell.ranges[j];
        ResidentRange& r = residents[id];
        --r.retained;
        if (!r.retained && !r.active) {
            retained -= ranges[id].bytes();
            if (r.loaded()) {
                RCache.set_Vertices(NULL,0);
                RCache.set_Indices(NULL);
                unload(id);
            }
        }
    }
    ++evictions;
    return true;
}

static void update(const Fvector& p)
{
    if (Device.dwFrame != visual_frame) {
        visual_frame = Device.dwFrame;
        // A storage stall should not consume the transition before a frame can show it.
        if (_valid(Device.fTimeDelta)) visual_time += clampr(Device.fTimeDelta,0.f,0.05f);
    }
    offer_next_textures();
    if (frozen || !_valid(p.x) || !_valid(p.z) ||
        (has_center && p.x == player_x && p.z == player_z)) return;
    const bool initial = !has_center;
    player_x = p.x;
    player_z = p.z;
    xr_cell_dynamic::area.x = player_x;
    xr_cell_dynamic::area.z = player_z;
    xr_cell_dynamic::area.centered = true;

    // Search a wider set of directory entries so small movements do not need a
    // full scan. Only cells intersecting the load circle can request reads.
    if (initial || _sqr(p.x-search_x)+_sqr(p.z-search_z) >= _sqr(side*.5f)) {
        search_x = p.x;
        search_z = p.z;
        candidate_cells.clear();
        const float search_radius2 = _sqr(load_radius+side);
        for (u32 i = 0; i < cells.size(); ++i)
            if (distance_squared(cells[i],p.x,p.z) <= search_radius2) candidate_cells.push_back(i);
    }
    const float load_radius2 = _sqr(load_radius), visible_radius2 = _sqr(visible_radius);
    next_cells.clear();
    next_load_cells.clear();
    for (u32 i = 0; i < candidate_cells.size(); ++i) {
        const u32 id = candidate_cells[i];
        const float distance = distance_squared(cells[id],p.x,p.z);
        if (distance <= load_radius2) next_load_cells.push_back(id);
        if (distance <= visible_radius2) next_cells.push_back(id);
    }
    has_center = true;
    if (!initial && next_cells == active_cells && next_load_cells == load_cells) return;
    LARGE_INTEGER begin, finish, frequency;
    QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&begin);
    active_cells.swap(next_cells);
    const u32 loads_before = loads, reuses_before = reuses, evictions_before = evictions;
    u32 next_active = 0, previous_load = 0, next_load = 0;
    u32 active_bytes = 0, retained = 0, active_ranges = 0, preload_candidates = 0;
    for (u32 i = 0; i < residents.size(); ++i) residents[i].active = residents[i].retained = 0;
    for (u32 i = 0; i < cells.size(); ++i) {
        CellState& cell = state[i];
        const bool needs = next_active < active_cells.size() && active_cells[next_active] == i;
        const bool was_in_load = previous_load < load_cells.size() && load_cells[previous_load] == i;
        const bool in_load = next_load < next_load_cells.size() && next_load_cells[next_load] == i;
        if (needs) ++next_active;
        if (was_in_load) ++previous_load;
        if (in_load) ++next_load;
        if (needs && !cell.active && cell.present) ++reuses;
        if (needs && !cell.active) {
            cell.from_opacity = initial ? 1.f : 0.f;
            cell.changed_at = visual_time;
            cell.coverage_frame = u32(-1);
        }
        cell.active = needs;
        if (needs) cell.present = true;
        // Consider offscreen cells once on entry. A cell rejected by the
        // history budget can try again on reentry or when it becomes visible.
        else if (in_load && !was_in_load && !cell.present) {
            cell.present = true;
            ++preload_candidates;
        }
        if (!cell.present) continue;
        for (u32 j = 0; j < cell.ranges.size(); ++j) {
            ResidentRange& r = residents[cell.ranges[j]];
            if (needs) ++r.active;
            else ++r.retained;
        }
    }
    const bool new_load_cells = next_load_cells != load_cells;
    load_cells.swap(next_load_cells);
    if (dds_ahead_active && new_load_cells) update_texture_candidates(p);
    for (u32 i = 0; i < residents.size(); ++i) {
        const ResidentRange& r = residents[i];
        if (r.active) { active_bytes += ranges[i].bytes(); ++active_ranges; }
        else if (r.retained) retained += ranges[i].bytes();
    }
    while (retained > retention_limit && evict_farthest(retained)) {}
    const u32 passes = preload_candidates ? 2 : 1;
    for (u32 pass = 0; pass != passes; ++pass) {
        PayloadReader reader;
        for (u32 i = 0; i < residents.size(); ++i) {
            ResidentRange& range = residents[i];
            if (!needs_range(i,pass)) continue;
            while (range.active || range.retained) {
                const LoadStatus status = load(i,pass,reader);
                if (status == load_ok) break;
                if (status == load_allocation_failed && evict_farthest(retained)) continue;
                Msg("XCEL_FAILURE range=%u offset=%u error=%u",i,ranges[i].offset,unsigned(status));
                FATAL("R1 cell payload could not be read, validated, or allocated");
                return;
            }
        }
    }
    ++updates;
    QueryPerformanceCounter(&finish);
    const double ms = frequency.QuadPart > 0 ? 1000.0*(finish.QuadPart-begin.QuadPart)/frequency.QuadPart : 0.0;
    Msg("XCEL_UPDATE id=%u x=%.6f z=%.6f active=%u active_bytes=%u old_bytes=%u loaded=%u reused=%u evicted=%u reads_total=%u bytes_total=%I64u ranges=%u preload_candidates=%u ms=%.3f",
        updates,p.x,p.z,u32(active_cells.size()),active_bytes,retained,loads-loads_before,reuses-reuses_before,evictions-evictions_before,loads,bytes_read,active_ranges,preload_candidates,ms);
}

static void overlay(const MeshRecord& mesh, u32 first, u32 count)
{
    DWORD z_write = 0;
    HW.pDevice->GetRenderState(D3DRS_ZWRITEENABLE,&z_write);
    if (!z_write) return;
    IDirect3DPixelShader9* original = NULL;
    if (FAILED(HW.pDevice->GetPixelShader(&original))) return;
    const D3DRENDERSTATETYPE states[] = {D3DRS_ZWRITEENABLE,D3DRS_ZFUNC,D3DRS_ALPHATESTENABLE,
        D3DRS_ALPHABLENDENABLE,D3DRS_SRCBLEND,D3DRS_DESTBLEND,D3DRS_BLENDOP,D3DRS_COLORWRITEENABLE};
    const DWORD values[] = {FALSE,D3DCMP_EQUAL,FALSE,TRUE,D3DBLEND_SRCALPHA,D3DBLEND_INVSRCALPHA,D3DBLENDOP_ADD,7};
    DWORD saved[sizeof(states)/sizeof(states[0])];
    for (u32 i = 0; i < sizeof(saved)/sizeof(saved[0]); ++i) {
        HW.pDevice->GetRenderState(states[i],&saved[i]);
        HW.pDevice->SetRenderState(states[i],values[i]);
    }
    HW.pDevice->SetPixelShader(green_shader);
    CHK_DX(HW.pDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST,mesh.vertex_base,0,mesh.vertex_count,first,count));
    HW.pDevice->SetPixelShader(original);
    for (u32 i = 0; i < sizeof(saved)/sizeof(saved[0]); ++i) HW.pDevice->SetRenderState(states[i],saved[i]);
    _RELEASE(original);
    ++green_draws;
}

static void submit(u32 binding_id, SGeometry* source, const MeshRecord& mesh, u32 index,
    u32 first, u32 count, bool current, float coverage)
{
    ref_geom& binding = bindings[binding_id];
    if (!&*binding) {
        IDirect3DVertexBuffer9* vb = residents[mesh.vertices].vb;
        IDirect3DIndexBuffer9* ib = residents[index].ib;
        if (source->vertex_space_xbox == absent)
            binding.create(&source->dcl->dcl_code[0],vb,ib);
        else if (!binding.create_xbox(&source->dcl->dcl_code[0],source->dcl->dcl_code.size(),mesh.stride,
            source->vertex_space_xbox,vb,ib)) {
            FATAL("Cannot bind the original declaration of a shared geometry range");
            return;
        }
    }
    RCache.set_Geometry(binding);
    ref_constant transition;
    if (coverage < 1.f) {
        transition = RCache.get_c("xr_spatial_fog_edge");
        if (&*transition) {
            RCache.set_c(&*transition,0.f,coverage,0.f,0.f);
            ++shader_fades;
        } else ++unsupported_fades;
    }
    RCache.Render(D3DPT_TRIANGLELIST,mesh.vertex_base,0,mesh.vertex_count,first,count);
    if (&*transition) RCache.set_c(&*transition,0.f,1.f,0.f,0.f);
    if (current) ++active_draws;
    else if (green_shader) overlay(mesh,first,count);
}

static bool draw(const IRender_Visual* visual, SGeometry* source, u32 first, u32 count)
{
    const u32 visual_id = find_visual_lookup(visual);
    if (visual_id == absent) return false;
    const MeshRecord& mesh = meshes[visual_id];
    if (u64(first)+count > mesh.index_count/3) {
        FATAL("R1 shared geometry LOD outside the original mesh");
        return true;
    }
    cell_shader_pair::Scope shader_pair(green_shader==NULL);
    const u32 start = visual_starts[visual_id], last = visual_starts[visual_id+1];
    if (mesh.indices != absent) {
        bool current = false;
        float coverage = 0.f;
        for (u32 i = start; i < last; ++i) {
            const u32 cell = fragments[i].cell;
            current = current || state[cell].active;
            coverage = _max(coverage,cell_coverage(cell));
            if (current && coverage >= 1.f) break;
        }
        if (coverage > 0.f)
            submit(start,source,mesh,mesh.indices,mesh.index_base+first*3,count,current,coverage);
        return true;
    }
    const u32 end = first + count;
    for (u32 i = start; i < last; ++i) {
        const FragmentRecord& f = fragments[i];
        const CellState& cell = state[f.cell];
        const float coverage = cell_coverage(f.cell);
        if (coverage <= 0.f) continue;
        const u32 index = cells[f.cell].indices;
        u32 from = 0, to = 0;
        if (f.lod_offset == absent) {
            if (end <= f.first_triangle || first >= f.first_triangle+f.triangles) continue;
            from = _max(first,f.first_triangle)-f.first_triangle;
            to = _min(end,f.first_triangle+f.triangles)-f.first_triangle;
        } else {
            const u32* ord = &residents[index].lod[f.lod_offset];
            from = std::lower_bound(ord,ord+f.triangles,first)-ord;
            to = std::lower_bound(ord+from,ord+f.triangles,end)-ord;
        }
        if (from == to) continue;
        submit(i,source,mesh,index,f.first_index+from*3,to-from,cell.active,coverage);
    }
    return true;
}

static void close()
{
    close_cell_textures();
    if (file == INVALID_HANDLE_VALUE) return;
    RCache.set_Vertices(NULL,0);
    RCache.set_Indices(NULL);
    for (u32 i = 0; i < residents.size(); ++i) unload(i);
    _RELEASE(green_shader);
    CloseHandle(file);
    file = INVALID_HANDLE_VALUE;
    Msg("XCEL_CLOSE updates=%u loads=%u reuses=%u evictions=%u bytes=%I64u active_draws=%u green_draws=%u",
        updates,loads,reuses,evictions,bytes_read,active_draws,green_draws);
    Msg("XCEL_FADE distance=%u appear=%u disappear=0 shader=%u unsupported=%u",
        distance_fades,appear_fades,shader_fades,unsupported_fades);
    updates = loads = reuses = evictions = active_draws = green_draws = 0;
    bytes_read = 0;
    has_center = frozen = false;
    visual_time = 0.f;
    visual_frame = u32(-1);
    shader_fades = unsupported_fades = distance_fades = appear_fades = 0;
    visual_ids.clear();
    close_visual_lookup();
    std::vector<CellRecord>().swap(cells);
    std::vector<u32>().swap(candidate_cells);
    std::vector<u32>().swap(active_cells);
    std::vector<u32>().swap(next_cells);
    std::vector<u32>().swap(load_cells);
    std::vector<u32>().swap(next_load_cells);
    std::vector<FragmentRecord>().swap(fragments);
    std::vector<MeshRecord>().swap(meshes);
    std::vector<RangeRecord>().swap(ranges);
    std::vector<ResidentRange>().swap(residents);
    std::vector<ref_geom>().swap(bindings);
    std::vector<CellState>().swap(state);
    std::vector<u32>().swap(visual_starts);
    ZeroMemory(&xr_cell_dynamic::area,sizeof(xr_cell_dynamic::area));
    ZeroMemory(&xr_cell_geometry_xbox,sizeof(xr_cell_geometry_xbox));
}

} // namespace r1_cell_cache
