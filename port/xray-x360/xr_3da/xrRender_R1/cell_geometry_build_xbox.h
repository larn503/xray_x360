#pragma once

#include "../../xrCore/xr_chunk_header.h"

namespace r1_cell_cache {

class CellCrc {
    u32 table[256];
public:
    CellCrc()
    {
        for (u32 i = 0; i < 256; ++i) {
            u32 n = i;
            for (u32 bit = 0; bit < 8; ++bit) n = (n >> 1) ^ ((n & 1) ? 0xedb88320u : 0);
            table[i] = n;
        }
    }
    u32 add(u32 partial, const BYTE* bytes, u32 count) const
    {
        for (u32 i = 0; i < count; ++i) partial = table[(partial ^ bytes[i]) & 255] ^ (partial >> 8);
        return partial;
    }
};

static bool archive_crc(const char* name, u32& result)
{
    const CLocatorAPI::file* file = FS.exist("$level$",name);
    if (!file || file->vfs == absent || !file->crc) return false;
    result = file->crc;
    return true;
}

static u32 geometry_identity(CStreamReader& geometry)
{
    u32 result;
    if (archive_crc("level.geom",result)) return result;
    CellCrc crc;
    std::vector<BYTE> block(128*1024);
    const u32 previous = geometry.tell();
    geometry.seek(0);
    u32 partial = absent;
    while (geometry.elapsed()) {
        const u32 bytes = _min(u32(block.size()),geometry.elapsed());
        geometry.r(&block[0],bytes);
        partial = crc.add(partial,&block[0],bytes);
    }
    geometry.seek(previous);
    return partial ^ absent;
}

static u32 level_identity(IReader& level)
{
    u32 result;
    if (archive_crc("level",result)) return result;
    const u32 previous = level.tell();
    level.seek(0);
    result = crc32(level.pointer(),level.length());
    level.seek(previous);
    return result;
}

class CellChunk {
    CStreamReader* owned;
    CellChunk(const CellChunk&);
    CellChunk& operator=(const CellChunk&);
public:
    explicit CellChunk(CStreamReader& source, u32 kind, u32 window = 256*1024)
        : owned(source.open_chunk(kind,window)) {}
    ~CellChunk() { if (owned) owned->close(); }
    CStreamReader* get() const { return owned; }
};

class CellPackBuilder {
    typedef std::pair<s32,s32> Coord;
    struct Point { float x,y,z; };
    struct VertexSource {
        u32 offset, stride, count;
        std::vector<xr_level_geom_decl> fields;
        std::vector<Point> positions;
    };
    struct IndexSource {
        std::vector<BYTE> bytes;
    };
    struct DraftCell {
        u32 id;
        std::vector<BYTE> indices;
        std::vector<u32> lod;
    };
    struct DraftFragment {
        FragmentRecord record;
        const DraftCell* owner;
    };
    struct Span {
        u32 source, first, end, visual;
        bool operator<(const Span& other) const
        {
            if (source != other.source) return source < other.source;
            if (first != other.first) return first < other.first;
            return end < other.end;
        }
    };
    struct Payload {
        const DraftCell* cell;
        u32 source, first, end;
        bool vertex;
    };

    const u32 side;
    u64 scratch_total;
    std::vector<VertexSource> vertices;
    std::vector<IndexSource> indices;
    std::map<Coord,DraftCell> grid;
    std::vector<DraftFragment> draft;
    std::vector<Span> vertex_spans, index_spans;
    std::vector<CellRecord> cells;
    std::vector<FragmentRecord> fragments;
    std::vector<MeshRecord> meshes;
    std::vector<Payload> payload;

    bool reserve_scratch(u32 n)
    {
        scratch_total += n;
        return scratch_total <= 96*1024*1024;
    }

    bool read_vertices(CStreamReader& file)
    {
        u32 count;
        if (!xr_level_geom_read_count_le(file,20,&count) || !count || count > 4096) return false;
        vertices.resize(count);
        std::vector<BYTE> scratch;
        for (u32 i = 0; i < count; ++i) {
            VertexSource& v = vertices[i];
            D3DVERTEXELEMENT9 mapped[MAXD3DDECLLENGTH+1];
            u32 position = absent, length = 0;
            bool terminated = false;
            for (; length <= MAXD3DDECLLENGTH; ++length) {
                xr_level_geom_decl f;
                if (!xr_level_geom_read_decl_le(file,&f) || !xr_level_geom_xbox_decl(f,&mapped[length])) return false;
                if (f.stream == 255) { terminated = true; break; }
                if (f.type == 2 && f.usage == 0 && f.usage_index == 0) position = f.offset;
                v.fields.push_back(f);
            }
            if (!terminated || !length || position == absent) return false;
            v.stride = D3DXGetDeclVertexSize(mapped,0);
            if (!v.stride || v.stride > 256 || position+12 > v.stride ||
                !xr_level_geom_xbox_payload_layout(&v.fields[0],length,v.stride) ||
                !xr_level_geom_read_u32_le(file,&v.count) || !v.count || v.count > file.elapsed()/v.stride ||
                v.count > 8000000 || !reserve_scratch(v.count*sizeof(Point))) return false;
            v.offset = file.tell();
            v.positions.resize(v.count);
            scratch.resize(2048*v.stride);
            for (u32 first = 0; first < v.count;) {
                const u32 n = _min(2048u,v.count-first);
                file.r(&scratch[0],n*v.stride);
                for (u32 j = 0; j < n; ++j) {
                    const BYTE* xyz = &scratch[j*v.stride+position];
                    Point& point = v.positions[first+j];
                    if (!xr_ogf_finite_float_le(xyz,point.x) || !xr_ogf_finite_float_le(xyz+4,point.y) ||
                        !xr_ogf_finite_float_le(xyz+8,point.z)) return false;
                }
                first += n;
            }
        }
        return file.elapsed() == 0;
    }

    bool read_indices(CStreamReader& file)
    {
        u32 count;
        if (!xr_level_geom_read_count_le(file,4,&count) || !count || count > 4096) return false;
        indices.resize(count);
        for (u32 i = 0; i < count; ++i) {
            u32 n;
            if (!xr_level_geom_read_count_le(file,2,&n) || !n || !reserve_scratch(n*2)) return false;
            indices[i].bytes.resize(n*2);
            file.r(&indices[i].bytes[0],n*2);
        }
        return file.elapsed() == 0;
    }

    static Point transformed(const Point& point, const float* transform)
    {
        if (!transform) return point;
        Point result = {
            point.x*transform[0]+point.y*transform[4]+point.z*transform[8]+transform[12],
            0.f,
            point.x*transform[2]+point.y*transform[6]+point.z*transform[10]+transform[14]
        };
        return result;
    }

    bool add_visual(u32 id, IReader& data)
    {
        const MeshRecord empty = {absent,absent,0,0,0,0,0};
        meshes.push_back(empty);
        xr_ogf_header_fields header;
        if (!xr_ogf_read_header_le(data,&header)) return false;
        if (header.type == MT_HIERRARHY || header.type == MT_LOD) return true;
        const bool tree = header.type == MT_TREE_ST || header.type == MT_TREE_PM;
        if (!tree && header.type != MT_NORMAL && header.type != MT_PROGRESSIVE) {
            Msg("XCEL_BUILD_UNSUPPORTED visual=%u type=%u",id,unsigned(header.type));
            return false;
        }
        xr_ogf_geometry_fields m;
        if (!xr_ogf_read_geometry_le(data,&m) || m.vertex_buffer >= vertices.size() || m.index_buffer >= indices.size()) return false;
        const VertexSource& v = vertices[m.vertex_buffer];
        const IndexSource& i = indices[m.index_buffer];
        if (m.vertex_count > 65536 || !xr_ogf_geometry_ranges_valid(m,vertices.size(),indices.size(),v.count,i.bytes.size()/2)) return false;
        const BYTE* native = &i.bytes[m.index_base*2];
        const u32 n = m.index_count/3;
        xr_ogf_tree_fields transform;
        if (tree && !xr_ogf_read_tree_le(data,&transform)) return false;
        const float* world = tree ? transform.transform : NULL;

        typedef std::map<Coord,std::vector<u32> > Groups;
        Groups groups;
        for (u32 t = 0; t < n; ++t) {
            Point point[3];
            for (u32 j = 0; j < 3; ++j) {
                const u32 index = xr_read_le16(native+6*t+2*j);
                if (index >= m.vertex_count) return false;
                point[j] = transformed(v.positions[m.vertex_base+index],world);
            }
            const float x = (point[0].x+point[1].x+point[2].x)/(3.f*side);
            const float z = (point[0].z+point[1].z+point[2].z)/(3.f*side);
            if (!_valid(x) || !_valid(z) || _abs(x) > 32766 || _abs(z) > 32766) return false;
            std::vector<u32>& group = groups[Coord(iFloor(x),iFloor(z))];
            if (!tree) group.push_back(t);
            if (groups.size() > max_cells) return false;
        }
        for (Groups::const_iterator g = groups.begin(); g != groups.end(); ++g) {
            DraftCell& cell = grid[g->first];
            const FragmentRecord blank = {id,0,0,0,absent,0};
            DraftFragment fragment = {blank,&cell};
            if (!tree) {
                const std::vector<u32>& order = g->second;
                FragmentRecord& f = fragment.record;
                f.first_index = cell.indices.size()/2;
                f.first_triangle = order.front();
                f.triangles = order.size();
                if (!reserve_scratch(6*f.triangles)) return false;
                for (u32 j = 0; j < order.size(); ++j)
                    cell.indices.insert(cell.indices.end(),native+6*order[j],native+6*order[j]+6);
                if (header.type == MT_PROGRESSIVE && order.back()-order.front()+1 != order.size()) {
                    f.lod_offset = cell.lod.size();
                    if (!reserve_scratch(f.triangles*4)) return false;
                    cell.lod.insert(cell.lod.end(),order.begin(),order.end());
                }
            }
            draft.push_back(fragment);
            if (grid.size() > max_cells || draft.size() > max_fragments) return false;
        }
        MeshRecord& out = meshes[id];
        out.vertex_count = m.vertex_count;
        out.index_count = m.index_count;
        out.stride = v.stride;
        const Span vs = {m.vertex_buffer,m.vertex_base,m.vertex_base+m.vertex_count,id};
        vertex_spans.push_back(vs);
        if (tree) {
            const Span is = {m.index_buffer,m.index_base,m.index_base+m.index_count,id};
            index_spans.push_back(is);
        }
        return true;
    }

    bool read_visuals(IReader& file)
    {
        // Physical ordering can differ from visual IDs in a mod level.
        typedef std::pair<BYTE*,u32> ChunkView;
        std::vector<ChunkView> views;
        BYTE* bytes = static_cast<BYTE*>(file.pointer());
        u32 pos = 0;
        while (pos < file.length()) {
            xr_chunk_header h;
            if (!xr_decode_chunk_header(bytes+pos,file.length()-pos,&h) || h.raw_id >= max_visuals || !h.size) return false;
            if (h.raw_id >= views.size()) views.resize(h.raw_id+1);
            if (views[h.raw_id].first) return false;
            views[h.raw_id] = ChunkView(bytes+pos+8,h.size);
            pos += 8+h.size;
        }
        for (u32 i = 0; i < views.size(); ++i) {
            if (!views[i].first) return false;
            IReader data(views[i].first,views[i].second);
            if (!add_visual(i,data)) {
                Msg("XCEL_BUILD_REJECT visual=%u",i);
                return false;
            }
        }
        return !draft.empty();
    }

    void merge(std::vector<Span>& spans, bool vertex)
    {
        std::sort(spans.begin(),spans.end());
        for (u32 start = 0; start < spans.size();) {
            const Span& first = spans[start];
            const u32 id = payload.size();
            Payload page = {NULL,first.source,first.first,first.end,vertex};
            do {
                const Span& span = spans[start++];
                page.end = _max(page.end,span.end);
                MeshRecord& mesh = meshes[span.visual];
                if (vertex) {
                    mesh.vertices = id;
                    mesh.vertex_base = span.first-first.first;
                } else {
                    mesh.indices = id;
                    mesh.index_base = span.first-first.first;
                }
            } while (start < spans.size() && spans[start].source == first.source && spans[start].first < page.end);
            payload.push_back(page);
        }
    }

    void assign_ranges()
    {
        for (std::map<Coord,DraftCell>::iterator it = grid.begin(); it != grid.end(); ++it) {
            DraftCell& cell = it->second;
            cell.id = cells.size();
            CellRecord record = {it->first.first,it->first.second,absent};
            if (!cell.indices.empty()) {
                record.indices = payload.size();
                const Payload page = {&cell,0,0,0,false};
                payload.push_back(page);
            }
            cells.push_back(record);
        }
        for (u32 i = 0; i < draft.size(); ++i) {
            draft[i].record.cell = draft[i].owner->id;
            fragments.push_back(draft[i].record);
        }
        merge(vertex_spans,true);
        merge(index_spans,false);
    }

    // Keep ranges used by the same cells adjacent for PayloadReader. The
    // three lowest distinct cell IDs form a bounded key even for a mesh
    // spanning the whole level. No extra data survives the build.
    struct RangeOrder {
        u16 keys[3];
        u32 original, destination;

        void add(u32 cell)
        {
            // Zero terminates a short key. max_cells is 32768.
            u16 key = u16(cell + 1);
            for (u32 j = 0; j != 3; ++j) {
                if (keys[j] == key) return;
                if (!keys[j]) { keys[j] = key; return; }
                if (key < keys[j]) std::swap(key,keys[j]);
            }
        }

        bool operator<(const RangeOrder& other) const
        {
            for (u32 j = 0; j != 3; ++j)
                if (keys[j] != other.keys[j]) return keys[j] < other.keys[j];
            return original < other.original;
        }
    };

    void group_ranges()
    {
        std::vector<DraftFragment>().swap(draft);
        std::vector<Span>().swap(vertex_spans);
        std::vector<Span>().swap(index_spans);
        const RangeOrder empty = {};
        std::vector<RangeOrder> order(payload.size(),empty);
        for (u32 i = 0; i < order.size(); ++i) order[i].original = i;
        for (u32 i = 0; i < cells.size(); ++i)
            if (cells[i].indices != absent) order[cells[i].indices].add(i);
        for (u32 i = 0; i < fragments.size(); ++i) {
            const FragmentRecord& f = fragments[i];
            const MeshRecord& m = meshes[f.visual];
            order[m.vertices].add(f.cell);
            if (m.indices != absent) order[m.indices].add(f.cell);
        }
        std::sort(order.begin(),order.end());
        for (u32 i = 0; i < order.size(); ++i) order[order[i].original].destination = i;
        for (u32 i = 0; i < cells.size(); ++i)
            if (cells[i].indices != absent) cells[i].indices = order[cells[i].indices].destination;
        for (u32 i = 0; i < meshes.size(); ++i) {
            MeshRecord& m = meshes[i];
            if (m.vertices != absent) m.vertices = order[m.vertices].destination;
            if (m.indices != absent) m.indices = order[m.indices].destination;
        }
        // Apply the permutation in place after remapping every reference.
        for (u32 i = 0; i < order.size(); ++i) {
            while (order[i].destination != i) {
                const u32 j = order[i].destination;
                std::swap(payload[i],payload[j]);
                std::swap(order[i].destination,order[j].destination);
            }
        }
    }

    static bool write_bytes(HANDLE file, const void* data, u32 bytes)
    {
        DWORD written;
        return !bytes || (WriteFile(file,data,bytes,&written,NULL) && written == bytes);
    }

    // The loader is closed during a rebuild. Borrow its CPU window so small
    // neighbouring payloads reach USB together, without a second buffer.
    struct PackWriter {
        HANDLE file;
        u32 used;
        explicit PackWriter(HANDLE output) : file(output), used(0) {}

        bool flush()
        {
            if (!write_bytes(file,payload_buffer,used)) return false;
            used = 0;
            return true;
        }

        bool append(const void* data, u32 bytes, u32& checksum)
        {
            if (!bytes) return true;
            const u8* src = static_cast<const u8*>(data);
            checksum = payload_crc(absent,src,bytes) ^ absent;
            while (bytes) {
                const u32 n = _min(bytes,u32(sizeof(payload_buffer))-used);
                memcpy(payload_buffer+used,src,n);
                src += n;
                used += n;
                bytes -= n;
                if (used == sizeof(payload_buffer) && !flush()) return false;
            }
            return true;
        }
    };

    static bool write_range(PackWriter& writer, const BYTE* vb, const BYTE* ib, const u32* lod, RangeRecord& r)
    {
        return writer.append(vb,r.vb_bytes,r.vb_crc) && writer.append(ib,r.ib_bytes,r.ib_crc) &&
            writer.append(lod,r.lod_bytes,r.lod_crc);
    }

    bool write(HANDLE output, CStreamReader& vb, u32 level_crc, u32 geom_crc)
    {
        Header h = {0x5843454c,version,0,cells.size(),meshes.size(),fragments.size(),0,level_crc,geom_crc,side,payload.size()};
        std::vector<RangeRecord> rows(payload.size());
        const u32 directory_size = cells.size()*sizeof(CellRecord)+fragments.size()*sizeof(FragmentRecord)+
            meshes.size()*sizeof(MeshRecord)+rows.size()*sizeof(RangeRecord);
        u32 at = sizeof(h)+directory_size;
        if (SetFilePointer(output,LONG(at),NULL,FILE_BEGIN) != at) return false;
        PackWriter writer(output);
        std::vector<BYTE> raw;
        for (u32 i = 0; i < payload.size(); ++i) {
            const Payload& page = payload[i];
            RangeRecord& r = rows[i];
            r.offset = at;
            const BYTE* vertex = NULL;
            const BYTE* index = NULL;
            const u32* lod = NULL;
            if (page.vertex) {
                const VertexSource& source = vertices[page.source];
                r.vb_bytes = (page.end-page.first)*source.stride;
                raw.resize(r.vb_bytes);
                vb.seek(source.offset+page.first*source.stride);
                vb.r(&raw[0],r.vb_bytes);
                if (!xr_level_geom_xbox_convert_payload_le(&raw[0],r.vb_bytes,page.end-page.first,source.stride,
                    &source.fields[0],source.fields.size())) return false;
                vertex = &raw[0];
            } else if (page.cell) {
                r.ib_bytes = page.cell->indices.size();
                r.lod_bytes = page.cell->lod.size()*4;
                index = &page.cell->indices[0];
                if (r.lod_bytes) lod = &page.cell->lod[0];
            } else {
                r.ib_bytes = (page.end-page.first)*2;
                index = &indices[page.source].bytes[page.first*2];
            }
            if (u64(at)+r.bytes() > 512*1024*1024 || !write_range(writer,vertex,index,lod,r)) return false;
            at += r.bytes();
        }
        if (!writer.flush()) return false;
        h.size = at;
        const CellCrc crc;
        u32 partial = crc.add(absent,reinterpret_cast<const BYTE*>(&cells[0]),cells.size()*sizeof(CellRecord));
        partial = crc.add(partial,reinterpret_cast<const BYTE*>(&fragments[0]),fragments.size()*sizeof(FragmentRecord));
        partial = crc.add(partial,reinterpret_cast<const BYTE*>(&meshes[0]),meshes.size()*sizeof(MeshRecord));
        h.directory_crc = crc.add(partial,reinterpret_cast<const BYTE*>(&rows[0]),rows.size()*sizeof(RangeRecord)) ^ absent;
        return SetFilePointer(output,0,NULL,FILE_BEGIN) == 0 && write_bytes(output,&h,sizeof(h)) &&
            write_bytes(output,&cells[0],cells.size()*sizeof(CellRecord)) &&
            write_bytes(output,&fragments[0],fragments.size()*sizeof(FragmentRecord)) &&
            write_bytes(output,&meshes[0],meshes.size()*sizeof(MeshRecord)) &&
            write_bytes(output,&rows[0],rows.size()*sizeof(RangeRecord)) && FlushFileBuffers(output);
    }

public:
    explicit CellPackBuilder(u32 side_m) : side(side_m), scratch_total(0) {}

    bool build(IReader& level, CStreamReader& geometry, u32 level_crc, u32 geom_crc, const char* path)
    {
        {
            CellChunk vb(geometry,fsL_VB), ib(geometry,fsL_IB);
            if (!vb.get() || !ib.get() || !read_vertices(*vb.get()) || !read_indices(*ib.get())) {
                Msg("XCEL_BUILD_REJECT stage=source_geometry");
                return false;
            }
        }
        IReader* visual = level.open_chunk(fsL_VISUALS);
        const bool parsed = visual && read_visuals(*visual);
        if (visual) visual->close();
        if (!parsed) return false;
        for (u32 i = 0; i < vertices.size(); ++i) std::vector<Point>().swap(vertices[i].positions);
        assign_ranges();
        if (payload.empty() || payload.size() > max_ranges) return false;
        group_ranges();

        // The second pass follows cell order instead of source file order.
        // Limit read amplification on seeks while retaining sequential reads
        // for the original scan above.
        CellChunk vb(geometry,fsL_VB,16*1024);
        if (!vb.get()) { Msg("XCEL_BUILD_REJECT stage=vertex_reopen"); return false; }

        char temporary[320];
        if (sprintf_s(temporary,sizeof(temporary),"%s.%08x.tmp",path,GetTickCount()) < 0) return false;
        HANDLE output = CreateFileA(temporary,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        if (output == INVALID_HANDLE_VALUE) {
            Msg("XCEL_BUILD_REJECT stage=temporary error=%u",GetLastError());
            return false;
        }
        const bool written = write(output,*vb.get(),level_crc,geom_crc);
        const bool closed = CloseHandle(output) != FALSE;
        if (!written || !closed || !MoveFileExA(temporary,path,MOVEFILE_REPLACE_EXISTING)) {
            Msg("XCEL_BUILD_REJECT stage=publish written=%u closed=%u error=%u",unsigned(written),unsigned(closed),GetLastError());
            DeleteFileA(temporary);
            return false;
        }
        Msg("XCEL_BUILD_DONE cells=%u visuals=%u fragments=%u ranges=%u scratch_bytes=%I64u",cells.size(),meshes.size(),
            fragments.size(),payload.size(),scratch_total);
        return true;
    }
};

} // namespace r1_cell_cache
