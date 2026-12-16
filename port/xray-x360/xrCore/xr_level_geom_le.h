#ifndef XR_LEVEL_GEOM_LE_H
#define XR_LEVEL_GEOM_LE_H

#include "xr_le_reader.h"

// Explicit PC-format reads for level.geom metadata. This does not change the
// generic IReader scalar methods or convert opaque vertex/index payloads.
struct xr_level_geom_decl {
    unsigned short stream;
    unsigned short offset;
    unsigned char type;
    unsigned char method;
    unsigned char usage;
    unsigned char usage_index;
};

struct xr_level_geom_slide_window {
    unsigned int offset;
    unsigned short num_tris;
    unsigned short num_verts;
};

template <typename reader_type>
inline bool xr_level_geom_read_u32_le(reader_type& reader, unsigned int* value)
{
    if (!value || reader.elapsed() < 4) return false;
    unsigned char bytes[4];
    reader.r(bytes, sizeof(bytes));
    *value = xr_read_le32(bytes);
    return true;
}

template <typename reader_type>
inline bool xr_level_geom_read_count_le(reader_type& reader,
    unsigned int minimum_entry_bytes, unsigned int* count)
{
    if (!minimum_entry_bytes || !xr_level_geom_read_u32_le(reader, count))
        return false;
    return *count <= reader.elapsed() / minimum_entry_bytes;
}

template <typename reader_type>
inline bool xr_level_geom_read_decl_le(reader_type& reader,
    xr_level_geom_decl* result)
{
    if (!result || reader.elapsed() < 8) return false;
    unsigned char bytes[8];
    reader.r(bytes, sizeof(bytes));
    result->stream = xr_read_le16(bytes);
    result->offset = xr_read_le16(bytes + 2);
    result->type = bytes[4];
    result->method = bytes[5];
    result->usage = bytes[6];
    result->usage_index = bytes[7];
    return true;
}

template <typename reader_type>
inline bool xr_level_geom_read_slide_window_le(reader_type& reader,
    xr_level_geom_slide_window* result)
{
    if (!result || reader.elapsed() < 8) return false;
    unsigned char bytes[8];
    reader.r(bytes, sizeof(bytes));
    result->offset = xr_read_le32(bytes);
    result->num_tris = xr_read_le16(bytes + 4);
    result->num_verts = xr_read_le16(bytes + 6);
    return true;
}

#endif
