// Included by FS.cpp and the isolated Xbox P1 reader fixture.
#ifdef _XBOX
#include "xr_lz_chunk_policy.h"
#endif
IReader* IReader::open_chunk(u32 ID)
{
    BOOL bCompressed;
    u32 dwSize = find_chunk(ID, &bCompressed);
    if (dwSize != 0) {
        if (bCompressed) {
#ifdef _XBOX
            u8* dest = 0;
            unsigned dest_sz = 0;
            if (!xr_decompress_lz_bounded(&dest, &dest_sz, pointer(), dwSize,
                XRAY_XBOX_MAX_DECODED_CHUNK)) return 0;
            return xr_new<CTempReader>(dest, dest_sz, tell() + dwSize);
#else
            BYTE* dest;
            unsigned dest_sz;
            _decompressLZ(&dest, &dest_sz, pointer(), dwSize);
            return xr_new<CTempReader>(dest, dest_sz, tell() + dwSize);
#endif
        } else {
            return xr_new<IReader>(pointer(), dwSize, tell() + dwSize);
        }
    } else return 0;
};
