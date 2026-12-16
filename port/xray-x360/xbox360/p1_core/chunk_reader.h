#ifndef XRAY_X360_P1_CHUNK_READER_H
#define XRAY_X360_P1_CHUNK_READER_H

#include "endian.h"
#include "../../xrCore/xr_chunk_header.h"

// FS.cpp writes each chunk as a little-endian ID, a little-endian payload
// size, then exactly that many payload bytes. The high ID bit marks LZ data.
struct xr_chunk_view {
    unsigned int id;
    unsigned int size;
    const unsigned char* data;
    bool compressed;
};

enum xr_chunk_result {
    xr_chunk_ok,
    xr_chunk_end,
    xr_chunk_malformed
};

inline xr_chunk_result xr_next_chunk(const unsigned char* bytes,
    unsigned int length, unsigned int* offset, xr_chunk_view* chunk)
{
    if (!bytes || !offset || !chunk || *offset > length)
        return xr_chunk_malformed;
    if (*offset == length)
        return xr_chunk_end;
    const unsigned char* header = bytes + *offset;
    xr_chunk_header decoded;
    if (!xr_decode_chunk_header(header, length - *offset, &decoded))
        return xr_chunk_malformed;

    chunk->id = decoded.raw_id & 0x7FFFFFFF;
    chunk->size = decoded.size;
    chunk->data = header + 8;
    chunk->compressed = (decoded.raw_id & 0x80000000) != 0;
    *offset += 8 + decoded.size;
    return xr_chunk_ok;
}

#endif
