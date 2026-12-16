#ifndef XR_ARCHIVE_FILE_CHUNK_H
#define XR_ARCHIVE_FILE_CHUNK_H

#include "xr_chunk_header.h"

// A file-backed counterpart to the IReader chunk scan. On success the file
// cursor is at the payload; all offsets are checked against the file length.
// The current archive descriptor stores a 32-bit length, so larger files fail
// closed until that descriptor is widened.
inline bool xr_find_file_chunk_le(HANDLE file, unsigned int id,
    unsigned int* payload_size, bool* compressed)
{
    if (!payload_size || !compressed || file == INVALID_HANDLE_VALUE)
        return false;
    *payload_size = 0;
    *compressed = false;
    DWORD high = 0;
    const DWORD file_size = GetFileSize(file, &high);
    if (high || file_size == INVALID_FILE_SIZE) return false;
    LONG seek_high = 0;
    if (SetFilePointer(file, 0, &seek_high, FILE_BEGIN) != 0 || seek_high)
        return false;
    unsigned int offset = 0;
    while (file_size - offset >= 8) {
        unsigned char bytes[8];
        DWORD read = 0;
        if (!ReadFile(file, bytes, sizeof(bytes), &read, 0) || read != sizeof(bytes))
            return false;
        xr_chunk_header header;
        if (!xr_decode_chunk_header(bytes, file_size - offset, &header))
            return false;
        offset += 8;
        if ((header.raw_id & 0x7FFFFFFFu) == id) {
            if (!header.size) return false;
            *payload_size = header.size;
            *compressed = (header.raw_id & 0x80000000u) != 0;
            return true;
        }
        offset += header.size; // validated against the remaining file length
        seek_high = 0;
        if (SetFilePointer(file, offset, &seek_high, FILE_BEGIN) != offset ||
            seek_high) return false;
    }
    return false;
}

#endif
