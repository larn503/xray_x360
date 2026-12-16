// Included by FS.cpp and the isolated Xbox P1 reader fixture.
#ifdef _XBOX
#include "xr_lz_chunk_policy.h"
#endif
void IReader::close()
{ xr_delete((IReader*)this); }

IReader* IReader::open_chunk_iterator(u32& ID, IReader* _prev)
{
    if (0==_prev) {
        rewind();
    } else {
        seek(_prev->iterpos);
        _prev->close();
    }

#ifdef _XBOX
    if (elapsed()<8) return NULL;
    xr_chunk_header header;
    if (!xr_decode_chunk_header((const u8*)pointer(), (u32)elapsed(), &header))
        return NULL;
    ID = header.raw_id;
    u32 _size = header.size;
    advance(8);
#else
    if (elapsed()<8) return NULL;
    ID = r_u32();
    u32 _size = r_u32();
#endif

    if (ID & CFS_CompressMark) {
#ifdef _XBOX
        u8* dest = 0;
        unsigned dest_sz = 0;
        if (!xr_decompress_lz_bounded(&dest, &dest_sz, pointer(), _size,
            XRAY_XBOX_MAX_DECODED_CHUNK)) return NULL;
        return xr_new<CTempReader>(dest, dest_sz, tell() + _size);
#else
        u8* dest;
        unsigned dest_sz;
        _decompressLZ(&dest,&dest_sz,pointer(),_size);
        return xr_new<CTempReader>(dest,dest_sz,tell()+_size);
#endif
    } else {
        return xr_new<IReader>(pointer(),_size,tell()+_size);
    }
}
