#ifndef XR_R1_LEVEL_SHADER_TABLE_XBOX_H
#define XR_R1_LEVEL_SHADER_TABLE_XBOX_H

#include "../../xrCore/xr_le_reader.h"
#include <string.h>

struct xr_r1_shader_name {
    char shader[512];
    char textures[512];
    bool reserved;
};

// The PC table stores NUL-terminated shader/texture-list pairs. A blank entry
// is reserved. Keep the original string512 bound and first-slash split.
template <typename reader_type>
inline bool xr_r1_shader_table_name(reader_type& reader, xr_r1_shader_name& name)
{
    name.shader[0] = name.textures[0] = 0;
    name.reserved = true;
    const int remaining = reader.elapsed();
    if (remaining <= 0 || !reader.pointer()) return false;
    const char* text = static_cast<const char*>(reader.pointer());
    const unsigned limit = remaining < 512 ? unsigned(remaining) : 512u;
    const char* end = static_cast<const char*>(memchr(text, 0, limit));
    if (!end) return false;
    const unsigned length = unsigned(end - text);
    if (length) {
        const char* slash = static_cast<const char*>(memchr(text, '/', length));
        if (!slash) return false;
        const unsigned shader_length = unsigned(slash - text);
        const unsigned texture_length = length - shader_length - 1;
        memcpy(name.shader, text, shader_length);
        name.shader[shader_length] = 0;
        memcpy(name.textures, slash + 1, texture_length);
        name.textures[texture_length] = 0;
        name.reserved = false;
    }
    reader.advance(length + 1);
    return true;
}

// Validate every entry before the caller allocates Shaders or creates resources.
// OGF v4 shader_id is u16, allowing at most 65,536 addressable table entries.
// Failure restores the input position and clears count. Success leaves the
// reader after the four-byte count, ready to consume the validated entries.
template <typename reader_type>
inline bool xr_r1_shader_table_begin(reader_type& reader, unsigned* count)
{
    if (!count) return false;
    *count = 0;
    if (reader.elapsed() < 4) return false;
    const int start = reader.tell();
    unsigned char bytes[4];
    reader.r(bytes, sizeof(bytes));
    const unsigned entries = xr_read_le32(bytes);
    if (entries > 0x10000u || entries > unsigned(reader.elapsed())) {
        reader.seek(start);
        return false;
    }
    const int names_start = reader.tell();
    xr_r1_shader_name name;
    for (unsigned i = 0; i != entries; ++i) {
        if (!xr_r1_shader_table_name(reader, name)) {
            reader.seek(start);
            return false;
        }
    }
    reader.seek(names_start);
    *count = entries;
    return true;
}

#endif
