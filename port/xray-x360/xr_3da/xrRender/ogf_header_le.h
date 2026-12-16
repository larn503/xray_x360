#ifndef XR_OGF_HEADER_LE_H
#define XR_OGF_HEADER_LE_H

#include "../../xrCore/xr_le_reader.h"
#include <string.h>

// OGF v4 is a PC file format: u8 version/type, u16 shader, ten IEEE floats.
// Do not read its numeric fields as a native PowerPC struct.
struct xr_ogf_header_fields {
    unsigned char version, type;
    unsigned short shader;
    float minimum[3], maximum[3], center[3], radius;
};

inline bool xr_ogf_finite_float_le(const unsigned char* bytes, float& value)
{
    const unsigned int bits = xr_read_le32(bytes);
    if ((bits & 0x7F800000u) == 0x7F800000u) return false;
    typedef char float_must_be_32_bits[sizeof(float) == 4 ? 1 : -1];
    memcpy(&value, &bits, sizeof(value));
    return true;
}

inline bool xr_ogf_decode_header_le(const unsigned char* bytes,
    unsigned int size, xr_ogf_header_fields* output)
{
    if (!bytes || !output || size != 44 || bytes[0] != 4 || bytes[1] > 11)
        return false;
    xr_ogf_header_fields fields;
    fields.version = bytes[0]; fields.type = bytes[1];
    fields.shader = xr_read_le16(bytes + 2);
    for (unsigned int i = 0; i != 3; ++i) {
        if (!xr_ogf_finite_float_le(bytes + 4 + i*4, fields.minimum[i]) ||
            !xr_ogf_finite_float_le(bytes + 16 + i*4, fields.maximum[i]) ||
            !xr_ogf_finite_float_le(bytes + 28 + i*4, fields.center[i]) ||
            fields.minimum[i] > fields.maximum[i]) return false;
    }
    if (!xr_ogf_finite_float_le(bytes + 40, fields.radius) || fields.radius < 0)
        return false;
    *output = fields;
    return true;
}

// Preserve the parent position on success and rejection. Only the child
// reader owns the header range, so a short header cannot borrow later chunks.
template <typename reader_type>
inline bool xr_ogf_read_header_le(reader_type& reader,
    xr_ogf_header_fields* output)
{
    if (!output) return false;
    const unsigned int position = reader.tell();
    reader_type* header = reader.open_chunk(1); // OGF_HEADER
    const bool ok = header && xr_ogf_decode_header_le(
        static_cast<const unsigned char*>(header->pointer()), header->length(), output);
    if (header) header->close();
    reader.seek(position);
    return ok;
}

#endif
