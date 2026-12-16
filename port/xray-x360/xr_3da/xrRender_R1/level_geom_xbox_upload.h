#ifdef _XBOX
#ifndef XR_LEVEL_GEOM_XBOX_UPLOAD_H
#define XR_LEVEL_GEOM_XBOX_UPLOAD_H

#include "level_geom_xbox_decl.h"
#include "level_geom_xbox_payload.h"

template <typename decl_vector, typename vb_vector, typename ib_vector>
inline void xr_level_geom_xbox_release_buffers(decl_vector& declarations,
    vb_vector& vertices, ib_vector& indices)
{
    for (u32 i = 0; i < vertices.size(); ++i)
        if (vertices[i]) vertices[i]->Release();
    for (u32 i = 0; i < indices.size(); ++i)
        if (indices[i]) indices[i]->Release();
    declarations.clear();
    vertices.clear();
    indices.clear();
}

// The same Xbox-only upload path is called by CRender::LoadBuffers and the
// linked real-resource probe. Windows retains its original R1 loader body.
typedef bool (*xr_defer_level_vertices)(CStreamReader&,u32,u32,const xr_level_geom_decl*,u32,IDirect3DVertexBuffer9**);

template <typename decl_vector, typename vb_vector, typename ib_vector>
inline bool xr_level_geom_xbox_upload(CStreamReader* base_fs,
    IDirect3DDevice9* device, u32 usage, u32 vb_chunk_id, u32 ib_chunk_id,
    decl_vector& declarations, vb_vector& vertices, ib_vector& indices,
    xr_defer_level_vertices defer_vertices = 0,
    bool (*defer_indices)(CStreamReader&,u32,IDirect3DIndexBuffer9**) = 0,
    bool* buffer_failure = 0)
{
    if (buffer_failure) *buffer_failure=false;
    if (!base_fs || !device || !vertices.empty() || !indices.empty() ||
        !declarations.empty() || !base_fs->find_chunk(vb_chunk_id)) return false;
    CStreamReader* fs = base_fs->open_chunk(vb_chunk_id);
    if (!fs) return false;
    bool valid = false;
    do {
        u32 count = 0;
        if (!xr_level_geom_read_count_le(*fs, 20, &count) || count > 4096) break;
        declarations.resize(count);
        vertices.resize(count);
        for (u32 i = 0; i < count; ++i) vertices[i] = 0;
        valid = true;
        for (u32 i = 0; i < count && valid; ++i) {
            D3DVERTEXELEMENT9 mapped[MAXD3DDECLLENGTH + 1];
            xr_level_geom_decl fields[MAXD3DDECLLENGTH + 1];
            u32 length = 0;
            for (; length < MAXD3DDECLLENGTH + 1; ++length) {
                xr_level_geom_decl field;
                if (!xr_level_geom_read_decl_le(*fs, &field) ||
                    !xr_level_geom_xbox_decl(field, &mapped[length])) {
                    valid = false; break;
                }
                fields[length] = field;
                if (field.stream == 0xFF) { ++length; break; }
            }
            if (!valid || !length || length > MAXD3DDECLLENGTH + 1 ||
                mapped[length - 1].Stream != 0xFF ||
                mapped[length - 1].Type != D3DDECLTYPE_UNUSED) {
                valid = false; break;
            }
            u32 vertex_count = 0;
            const u32 stride = D3DXGetDeclVertexSize(mapped, 0);
            if (!xr_level_geom_read_u32_le(*fs, &vertex_count) || !stride ||
                vertex_count > fs->elapsed() / stride ||
                !xr_level_geom_xbox_payload_layout(fields, length - 1, stride)) {
                valid = false; break;
            }
            declarations[i].resize(length);
            CopyMemory(declarations[i].begin(), mapped,
                length * sizeof(D3DVERTEXELEMENT9));
            if (defer_vertices) {
                valid = defer_vertices(*fs,vertex_count,stride,fields,length-1,&vertices[i]);
                continue;
            }
            const u32 bytes = vertex_count * stride;
            if (FAILED(device->CreateVertexBuffer(bytes, usage, 0,
                D3DPOOL_MANAGED, &vertices[i], 0))) {
                if (buffer_failure) *buffer_failure=true;
                valid = false; break;
            }
            BYTE* target = 0;
            if (FAILED(vertices[i]->Lock(0, 0, (void**)&target, 0))) {
                if (buffer_failure) *buffer_failure=true;
                valid = false; break;
            }
            fs->r(target, bytes);
            const bool converted = xr_level_geom_xbox_convert_payload_le(
                target, bytes, vertex_count, stride, fields, length - 1);
            const HRESULT unlocked = vertices[i]->Unlock();
            if (!converted || FAILED(unlocked)) { valid = false; break; }
        }
        if (valid && fs->elapsed() != 0) valid = false;
    } while (false);
    fs->close();
    if (!valid) {
        xr_level_geom_xbox_release_buffers(declarations, vertices, indices);
        return false;
    }

    if (base_fs->find_chunk(ib_chunk_id)) {
        fs = defer_indices ? base_fs->open_chunk(ib_chunk_id,32u*1024u) : base_fs->open_chunk(ib_chunk_id);
        if (!fs) {
            xr_level_geom_xbox_release_buffers(declarations, vertices, indices);
            return false;
        }
        valid = false;
        do {
            u32 count = 0;
            if (!xr_level_geom_read_count_le(*fs, 4, &count) || count > 4096) break;
            indices.resize(count);
            for (u32 i = 0; i < count; ++i) indices[i] = 0;
            valid = true;
            for (u32 i = 0; i < count && valid; ++i) {
                u32 index_count = 0;
                if (!xr_level_geom_read_count_le(*fs, 2, &index_count)) {
                    valid = false; break;
                }
                const u32 bytes = index_count * 2;
                if (defer_indices && index_count && bytes <= 2u*1024*1024) {
                    valid = defer_indices(*fs,index_count,&indices[i]);
                    continue;
                }
                if (FAILED(device->CreateIndexBuffer(bytes, usage,
                    D3DFMT_LE_INDEX16, D3DPOOL_MANAGED, &indices[i], 0))) {
                    if (buffer_failure) *buffer_failure=true;
                    valid = false; break;
                }
                BYTE* target = 0;
                if (FAILED(indices[i]->Lock(0, 0, (void**)&target, 0))) {
                    if (buffer_failure) *buffer_failure=true;
                    valid = false; break;
                }
                fs->r(target, bytes);
                if (FAILED(indices[i]->Unlock())) { valid = false; break; }
            }
            if (valid && fs->elapsed() != 0) valid = false;
        } while (false);
        fs->close();
        if (!valid) {
            xr_level_geom_xbox_release_buffers(declarations, vertices, indices);
            return false;
        }
    }
    return true;
}

#endif
#else
#ifndef XR_LEVEL_GEOM_XBOX_UPLOAD_H
#define XR_LEVEL_GEOM_XBOX_UPLOAD_H


#endif
#endif
