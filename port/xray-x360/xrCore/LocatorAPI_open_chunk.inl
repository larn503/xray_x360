// Included by LocatorAPI.cpp and the isolated Xbox P1 file fixture.
#ifdef _XBOX
#include "xr_archive_file_chunk.h"
#include "xr_lz_chunk_policy.h"
#endif
IReader* open_chunk(void* ptr, u32 ID)
{
#ifdef _XBOX
    u32 size = 0;
    bool compressed = false;
    if (!xr_find_file_chunk_le((HANDLE)ptr, ID, &size, &compressed) ||
        size > XRAY_XBOX_MAX_DECODED_CHUNK) return 0;
    u8* source = xr_alloc<u8>(size);
    if (!source) return 0;
    DWORD read = 0;
    if (!ReadFile((HANDLE)ptr, source, size, &read, 0) || read != size) {
        xr_free(source);
        return 0;
    }
    if (!compressed) return xr_new<CTempReader>(source, size, 0);
    // .db* uses the game startup transform; .xdb disables it in ProcessArchive.
    if (g_temporary_stuff) g_temporary_stuff(source, size, source);
    u8* decoded = 0;
    unsigned decoded_size = 0;
    const bool ok = xr_decompress_lz_bounded(&decoded, &decoded_size,
        source, size, XRAY_XBOX_MAX_DECODED_CHUNK);
    xr_free(source);
    if (!ok) return 0;
    return xr_new<CTempReader>(decoded, decoded_size, 0);
#else
    BOOL            res;
    u32             dwType, dwSize;
    DWORD           read_byte;
    u32 pt          = SetFilePointer(ptr,0,0,FILE_BEGIN); VERIFY(pt!=INVALID_SET_FILE_POINTER);
    while (true){
        res         = ReadFile (ptr,&dwType,4,&read_byte,0);
        VERIFY(res&&(read_byte==4));
        res         = ReadFile (ptr,&dwSize,4,&read_byte,0);
        VERIFY(res&&(read_byte==4));
        if ((dwType&(~CFS_CompressMark)) == ID) {
            u8* src_data = xr_alloc<u8>(dwSize);
            res         = ReadFile (ptr,src_data,dwSize,&read_byte,0); VERIFY(res&&(read_byte==dwSize));
            if (dwType&CFS_CompressMark) {
                BYTE*       dest;
                unsigned    dest_sz;
                if (g_temporary_stuff)
                    g_temporary_stuff (src_data,dwSize,src_data);
                _decompressLZ (&dest,&dest_sz,src_data,dwSize);
                xr_free     (src_data);
                return xr_new<CTempReader>(dest,dest_sz,0);
            } else {
                return xr_new<CTempReader>(src_data,dwSize,0);
            }
        }else{
            pt      = SetFilePointer(ptr,dwSize,0,FILE_CURRENT);
            if (pt==INVALID_SET_FILE_POINTER) return 0;
        }
    }
    return 0;
#endif
};
