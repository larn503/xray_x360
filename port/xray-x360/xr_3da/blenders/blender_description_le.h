#ifndef XR_BLENDER_DESCRIPTION_LE_H
#define XR_BLENDER_DESCRIPTION_LE_H

#include "../../xrCore/xr_le_reader.h"
#include <string.h>

// Serialized PC CBlender_DESC is pack(4), 176 bytes. Never reinterpret it as
// a native Xenon class: CLASS_ID, timestamp and version are little-endian.
struct xr_blender_description_fields {
    unsigned int class_high, class_low;
    char name[128];
    char computer[32];
    unsigned int timestamp;
    unsigned short version;
};

inline bool xr_decode_blender_description_le(const unsigned char* bytes,
    unsigned int size, xr_blender_description_fields* output)
{
    if (!bytes || !output || size != 176 || !bytes[8] ||
        !memchr(bytes+8,0,128) || !memchr(bytes+136,0,32)) return false;
    xr_blender_description_fields decoded;
    decoded.class_low=xr_read_le32(bytes);
    decoded.class_high=xr_read_le32(bytes+4);
    memcpy(decoded.name,bytes+8,sizeof(decoded.name));
    memcpy(decoded.computer,bytes+136,sizeof(decoded.computer));
    decoded.timestamp=xr_read_le32(bytes+168);
    decoded.version=xr_read_le16(bytes+172);
    *output=decoded;
    return true;
}

template <typename reader_type>
inline bool xr_read_blender_description_le(reader_type& reader,
    xr_blender_description_fields* output)
{
    if (!output || reader.elapsed() < 176) return false;
    const unsigned int position=reader.tell();
    unsigned char bytes[176];
    reader.r(bytes,sizeof(bytes));
    if (!xr_decode_blender_description_le(bytes,sizeof(bytes),output)) {
        reader.seek(position);
        return false;
    }
    return true;
}
#endif
