#ifndef XR_LZ_FRAME_H
#define XR_LZ_FRAME_H

#include "xr_le_reader.h"

enum xr_lz_frame_result {
    xr_lz_frame_ok,
    xr_lz_frame_truncated,
    xr_lz_frame_empty,
    xr_lz_frame_too_large
};

// LzHuf's first four bytes declare the uncompressed byte count in PC order.
// This only checks the frame prefix; it does not validate or decode the bitstream.
inline xr_lz_frame_result xr_read_lz_frame_size(const unsigned char* bytes,
    unsigned int compressed_size, unsigned int max_output,
    unsigned int* output_size)
{
    if (output_size) *output_size = 0;
    if (!bytes || !output_size || compressed_size < 4)
        return xr_lz_frame_truncated;

    const unsigned int declared = xr_read_le32(bytes);
    if (declared == 0)
        return xr_lz_frame_empty;
    if (compressed_size == 4)
        return xr_lz_frame_truncated;
    // IReader lengths and positions are signed int in the current engine.
    if (declared > max_output || declared > 0x7FFFFFFFu)
        return xr_lz_frame_too_large;

    *output_size = declared;
    return xr_lz_frame_ok;
}

#endif
