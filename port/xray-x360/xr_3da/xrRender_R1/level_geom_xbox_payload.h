#ifndef XR_LEVEL_GEOM_XBOX_PAYLOAD_H
#define XR_LEVEL_GEOM_XBOX_PAYLOAD_H

#include "../../xrCore/xr_level_geom_le.h"
#include <string.h>

// Only the declaration types observed in the inspected SoC level.geom are
// accepted. Unknown formats must not be silently copied into Xbox buffers.
inline unsigned int xr_level_geom_pc_field_size(unsigned char type)
{
    switch (type) {
    case 2: return 12; // FLOAT3
    case 4: return 4;  // D3DCOLOR
    case 6: return 4;  // SHORT2
    case 7: return 8;  // SHORT4
    default: return 0;
    }
}

inline bool xr_level_geom_xbox_payload_layout(const xr_level_geom_decl* fields,
    unsigned int field_count, unsigned int stride)
{
    if (!fields || !field_count || !stride || field_count > 64) return false;
    for (unsigned int i = 0; i < field_count; ++i) {
        const unsigned int width = xr_level_geom_pc_field_size(fields[i].type);
        if (fields[i].stream != 0 || fields[i].method != 0 || !width ||
            width > stride || fields[i].offset > stride - width) return false;
        for (unsigned int j = 0; j < i; ++j) {
            const unsigned int prior_width = xr_level_geom_pc_field_size(fields[j].type);
            if (fields[i].offset < fields[j].offset + prior_width &&
                fields[j].offset < fields[i].offset + width) return false;
        }
    }
    return true;
}

inline bool xr_level_geom_xbox_convert_payload_le(unsigned char* payload,
    unsigned int payload_bytes, unsigned int vertex_count, unsigned int stride,
    const xr_level_geom_decl* fields, unsigned int field_count)
{
    if (!payload || !xr_level_geom_xbox_payload_layout(fields, field_count, stride) ||
        vertex_count > payload_bytes / stride) return false;
    for (unsigned int vertex = 0; vertex < vertex_count; ++vertex) {
        unsigned char* base = payload + vertex * stride;
        for (unsigned int field = 0; field < field_count; ++field) {
            unsigned char* values = base + fields[field].offset;
            const unsigned int width = xr_level_geom_pc_field_size(fields[field].type);
            const unsigned int component_width =
                (fields[field].type == 6 || fields[field].type == 7) ? 2 : 4;
            for (unsigned int offset = 0; offset < width; offset += component_width) {
                if (component_width == 2) {
                    const unsigned short value = xr_read_le16(values + offset);
                    memcpy(values + offset, &value, sizeof(value));
                } else {
                    const unsigned int value = xr_read_le32(values + offset);
                    memcpy(values + offset, &value, sizeof(value));
                }
            }
        }
    }
    return true;
}

#endif
