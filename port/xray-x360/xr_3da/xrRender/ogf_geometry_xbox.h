#ifndef XR_OGF_GEOMETRY_XBOX_H
#define XR_OGF_GEOMETRY_XBOX_H

#ifdef _XBOX
#include "ogf_geometry_le.h"
#include "../xrRender_R1/level_index_binding_xbox.h"

template <typename decl_vector, typename vb_vector, typename ib_vector>
inline bool xr_ogf_geometry_buffers_valid(const xr_ogf_geometry_fields& fields,
    decl_vector& declarations, vb_vector& vertices, ib_vector& indices,
    unsigned (*source_bytes)(IDirect3DVertexBuffer9*,unsigned) = 0)
{
    if (fields.vertex_buffer >= vertices.size() || fields.vertex_buffer >= declarations.size() ||
        fields.index_buffer >= indices.size() || !vertices[fields.vertex_buffer] ||
        !indices[fields.index_buffer] || declarations[fields.vertex_buffer].size() < 2)
    {
        Msg("R1_GEOMETRY_INVALID stage=pool_refs vb=%u ib=%u",fields.vertex_buffer,fields.index_buffer);return false;
    }
    const unsigned int stride = D3DXGetDeclVertexSize(declarations[fields.vertex_buffer].begin(), 0);
    if (!stride) { Msg("R1_GEOMETRY_INVALID stage=stride");return false; }
    D3DVERTEXBUFFER_DESC vertex_desc;
    D3DINDEXBUFFER_DESC index_desc;
    ZeroMemory(&vertex_desc,sizeof(vertex_desc));ZeroMemory(&index_desc,sizeof(index_desc));
    IDirect3DIndexBuffer9* ib = indices[fields.index_buffer];
    const u32 logicalCount = xr_level_indices_xbox.count ? xr_level_indices_xbox.count(ib) : 0;
    if (FAILED(vertices[fields.vertex_buffer]->GetDesc(&vertex_desc)) ||
        FAILED(indices[fields.index_buffer]->GetDesc(&index_desc)) ||
        (source_bytes ? source_bytes(vertices[fields.vertex_buffer],vertex_desc.Size) : vertex_desc.Size) % stride || index_desc.Size % 2 ||
        index_desc.Format != D3DFMT_LE_INDEX16 ||
        !xr_ogf_geometry_ranges_valid(fields, vertices.size(), indices.size(),
            (source_bytes ? source_bytes(vertices[fields.vertex_buffer],vertex_desc.Size) : vertex_desc.Size) / stride,
            logicalCount ? logicalCount : index_desc.Size / 2)) {
        Msg("R1_GEOMETRY_INVALID stage=descriptors stride=%u vb_bytes=%u ib_bytes=%u format=%08x expected=%08x vbase=%u vertices=%u ibase=%u indices=%u",
            stride,vertex_desc.Size,index_desc.Size,unsigned(index_desc.Format),unsigned(D3DFMT_LE_INDEX16),
            fields.vertex_base,fields.vertex_count,fields.index_base,fields.index_count);
        return false;
    }
    xr_level_index_view view;
    const BYTE* bytes = view.open(ib,fields.index_base,fields.index_count);
    if (!bytes) {
        Msg("R1_GEOMETRY_INVALID stage=index_lock base=%u count=%u",fields.index_base,fields.index_count);return false;
    }
    const bool valid = xr_ogf_geometry_indices_valid(
        bytes, fields.index_count * 2,
        fields.vertex_count, fields.index_count);
    const bool unlocked = view.close();
    if (!valid) {
        Msg("R1_GEOMETRY_INVALID stage=index_values ibase=%u count=%u vertices=%u",fields.index_base,fields.index_count,fields.vertex_count);
    }
    return valid && unlocked;
}
#endif

#endif
