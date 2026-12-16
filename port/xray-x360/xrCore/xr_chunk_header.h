#ifndef XR_CHUNK_HEADER_H
#define XR_CHUNK_HEADER_H

#include "xr_le_reader.h"

struct xr_chunk_header {
    unsigned int raw_id;
    unsigned int size;
};

// remaining includes the eight header bytes. Subtraction avoids size overflow.
inline bool xr_decode_chunk_header(const unsigned char* bytes,
    unsigned int remaining, xr_chunk_header* chunk)
{
    if (!bytes || !chunk || remaining < 8)
        return false;
    const unsigned int size = xr_read_le32(bytes + 4);
    if (size > remaining - 8)
        return false;
    chunk->raw_id = xr_read_le32(bytes);
    chunk->size = size;
    return true;
}

// The physical walk is equivalent to open_chunk(0), open_chunk(1), ... only
// for a complete directory of nonempty, uncompressed chunks in numeric order.
inline bool xr_dense_chunk_directory_le(const unsigned char* bytes, unsigned int size)
{
    if (!bytes && size) return false;
    unsigned int offset = 0;
    unsigned int id = 0;
    while (offset < size) {
        xr_chunk_header chunk;
        if (!xr_decode_chunk_header(bytes + offset, size - offset, &chunk) ||
            chunk.raw_id != id || !chunk.size)
            return false;
        offset += 8 + chunk.size;
        ++id;
    }
    return true;
}

// Shared by the Xbox IReaderBase path and the isolated P1 reader fixture.
// The reader supplies seek, elapsed, r and advance, so mapped windows need
// no contiguous pointer to the entire file.
template <typename reader_type>
inline unsigned int xr_find_chunk_le(reader_type& reader, unsigned int id,
    unsigned int* raw_id)
{
    reader.seek(0);
    while (reader.elapsed() > 0) {
        const unsigned int remaining = static_cast<unsigned int>(reader.elapsed());
        if (remaining < 8) return 0;
        unsigned char bytes[8];
        reader.r(bytes, 8);
        xr_chunk_header header;
        if (!xr_decode_chunk_header(bytes, remaining, &header)) return 0;
        if ((header.raw_id & 0x7FFFFFFF) == id) {
            if (raw_id) *raw_id = header.raw_id;
            return header.size;
        }
        if (header.size > 0x7FFFFFFF) return 0; // advance takes int
        reader.advance(static_cast<int>(header.size));
    }
    return 0;
}

#endif
