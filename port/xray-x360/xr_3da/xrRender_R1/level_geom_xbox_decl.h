#ifndef XR_LEVEL_GEOM_XBOX_DECL_H
#define XR_LEVEL_GEOM_XBOX_DECL_H

#ifdef _XBOX
#include "../../xrCore/xr_level_geom_le.h"

// level.geom stores PC D3DDECLTYPE byte IDs. XDK D3DDECLTYPE values encode
// GPU format/endian/swizzle and cannot be copied from that serialized byte.
inline bool xr_level_geom_xbox_decl(const xr_level_geom_decl& source,
    D3DVERTEXELEMENT9* target)
{
    if (!target) return false;
    if (source.stream == 0xff) {
        if (source.type != 17 || source.offset != 0) return false;
        const D3DVERTEXELEMENT9 end = D3DDECL_END();
        *target = end;
        return true;
    }
    // This loader creates one vertex buffer per declaration.
    if (source.stream != 0 || source.method != D3DDECLMETHOD_DEFAULT)
        return false;

    DWORD type;
    switch (source.type) {
    case 0: type = D3DDECLTYPE_FLOAT1; break;
    case 1: type = D3DDECLTYPE_FLOAT2; break;
    case 2: type = D3DDECLTYPE_FLOAT3; break;
    case 3: type = D3DDECLTYPE_FLOAT4; break;
    case 4: type = D3DDECLTYPE_D3DCOLOR; break;
    case 5: type = D3DDECLTYPE_UBYTE4; break;
    case 6: type = D3DDECLTYPE_SHORT2; break;
    case 7: type = D3DDECLTYPE_SHORT4; break;
    case 8: type = D3DDECLTYPE_UBYTE4N; break;
    case 9: type = D3DDECLTYPE_SHORT2N; break;
    case 10: type = D3DDECLTYPE_SHORT4N; break;
    case 11: type = D3DDECLTYPE_USHORT2N; break;
    case 12: type = D3DDECLTYPE_USHORT4N; break;
    case 13: type = D3DDECLTYPE_UDEC3; break;
    case 14: type = D3DDECLTYPE_DEC3N; break;
    case 15: type = D3DDECLTYPE_FLOAT16_2; break;
    case 16: type = D3DDECLTYPE_FLOAT16_4; break;
    default: return false;
    }
    target->Stream = source.stream;
    target->Offset = source.offset;
    target->Type = type;
    target->Method = source.method;
    target->Usage = source.usage;
    target->UsageIndex = source.usage_index;
    return true;
}

#endif

#endif
