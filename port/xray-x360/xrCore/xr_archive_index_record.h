#ifndef XR_ARCHIVE_INDEX_RECORD_H
#define XR_ARCHIVE_INDEX_RECORD_H

#include "xr_le_reader.h"

// The protected SoC index stores a little-endian 16-bit body length, then
// real size, stored size, CRC, raw name bytes, and archive offset.
struct xr_archive_index_record {
    unsigned int real_size;
    unsigned int stored_size;
    unsigned int crc;
    unsigned int offset;
    const unsigned char* name;
    unsigned int name_length;
    unsigned int total_size;
};

inline bool xr_read_archive_index_record_le(const unsigned char* bytes,
    unsigned int remaining, unsigned int archive_size,
    unsigned int name_capacity, xr_archive_index_record* result)
{
    if (!bytes || !result || remaining < 2 || name_capacity == 0)
        return false;
    const unsigned int body_size = xr_read_le16(bytes);
    // Four 32-bit fields surround the name. Match the original 1024-byte
    // scratch buffer's strict upper bound; a zero-length name is preserved.
    if (body_size < 16 || body_size >= 1024 || body_size > remaining - 2)
        return false;
    const unsigned int name_length = body_size - 16;
    if (name_length >= name_capacity) return false; // appended NUL
    const unsigned char* body = bytes + 2;
    const unsigned int stored_size = xr_read_le32(body + 4);
    const unsigned int offset = xr_read_le32(body + body_size - 4);
    if (offset > archive_size || stored_size > archive_size - offset)
        return false;
    result->real_size = xr_read_le32(body);
    result->stored_size = stored_size;
    result->crc = xr_read_le32(body + 8);
    result->offset = offset;
    result->name = body + 12;
    result->name_length = name_length;
    result->total_size = body_size + 2;
    return true;
}

inline bool xr_validate_archive_index_le(const unsigned char* bytes,
    unsigned int size, unsigned int archive_size, unsigned int name_capacity)
{
    if (!bytes || !size) return false;
    unsigned int position = 0;
    while (position < size) {
        xr_archive_index_record record;
        if (!xr_read_archive_index_record_le(bytes + position,
            size - position, archive_size, name_capacity, &record))
            return false;
        position += record.total_size;
    }
    return position == size;
}

#endif
