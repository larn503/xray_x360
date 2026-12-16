#ifndef XR_OGF_GEOMETRY_LE_H
#define XR_OGF_GEOMETRY_LE_H

#include "../../xrCore/xr_le_reader.h"

struct xr_ogf_geometry_fields {
    unsigned int vertex_buffer, vertex_base, vertex_count;
    unsigned int index_buffer, index_base, index_count;
};

inline bool xr_ogf_decode_geometry_le(const unsigned char* bytes,
    unsigned int size, xr_ogf_geometry_fields* output)
{
    if (!bytes || !output || size != 24) return false;
    xr_ogf_geometry_fields fields;
    fields.vertex_buffer = xr_read_le32(bytes);
    fields.vertex_base = xr_read_le32(bytes + 4);
    fields.vertex_count = xr_read_le32(bytes + 8);
    fields.index_buffer = xr_read_le32(bytes + 12);
    fields.index_base = xr_read_le32(bytes + 16);
    fields.index_count = xr_read_le32(bytes + 20);
    if (!fields.vertex_count || !fields.index_count || fields.index_count % 3)
        return false;
    *output = fields;
    return true;
}

template <typename reader_type>
inline bool xr_ogf_read_geometry_le(reader_type& reader,
    xr_ogf_geometry_fields* output)
{
    if (!output) return false;
    const unsigned int position = reader.tell();
    reader_type* chunk = reader.open_chunk(21); // OGF_GCONTAINER
    const bool valid = chunk && xr_ogf_decode_geometry_le(
        static_cast<const unsigned char*>(chunk->pointer()), chunk->length(), output);
    if (chunk) chunk->close();
    reader.seek(position);
    return valid;
}

inline bool xr_ogf_geometry_ranges_valid(const xr_ogf_geometry_fields& fields,
    unsigned int vertex_buffers, unsigned int index_buffers,
    unsigned int vertices, unsigned int indices)
{
    return fields.vertex_buffer < vertex_buffers && fields.index_buffer < index_buffers &&
        fields.vertex_count && fields.index_count && fields.index_count % 3 == 0 &&
        fields.vertex_base <= vertices && fields.vertex_count <= vertices - fields.vertex_base &&
        fields.index_base <= indices && fields.index_count <= indices - fields.index_base;
}

// level.geom keeps index payloads little-endian and marks the GPU buffer with
// D3DFMT_LE_INDEX16. CPU validation must use that same byte contract.
inline bool xr_ogf_geometry_indices_valid(const unsigned char* bytes,
    unsigned int size, unsigned int vertex_count, unsigned int index_count)
{
    if (!bytes || !vertex_count || !index_count || index_count % 3 ||
        index_count > size / 2 || size % 2 || index_count != size / 2) return false;
    for (unsigned int i = 0; i != index_count; ++i)
        if (xr_read_le16(bytes + i * 2) >= vertex_count) return false;
    return true;
}

#endif
