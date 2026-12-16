#pragma once

// gamemtl.xr is serialized in PC byte order. Keep the ordinary Windows
// IReader calls; only the Xbox material-library fields need conversion.
#ifdef _XBOX
#include "../../xrCore/xr_le_reader.h"

inline u16 gamemtl_read_u16(IReader& reader)
{
    u8 bytes[2];
    reader.r(bytes, sizeof(bytes));
    return xr_read_le16(bytes);
}

inline u32 gamemtl_read_u32(IReader& reader)
{
    u8 bytes[4];
    reader.r(bytes, sizeof(bytes));
    return xr_read_le32(bytes);
}

inline float gamemtl_read_float(IReader& reader)
{
    const u32 bits = gamemtl_read_u32(reader);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}
#else
inline u16 gamemtl_read_u16(IReader& reader) { return reader.r_u16(); }
inline u32 gamemtl_read_u32(IReader& reader) { return reader.r_u32(); }
inline float gamemtl_read_float(IReader& reader) { return reader.r_float(); }
#endif
