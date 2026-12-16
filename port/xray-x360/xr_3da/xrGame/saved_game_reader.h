#pragma once

class IReader;

enum xr_save_read_error {
    xr_save_read_ok, xr_save_read_extent, xr_save_read_position,
    xr_save_read_truncated, xr_save_read_null, xr_save_read_magic,
    xr_save_read_version, xr_save_read_size, xr_save_read_budget,
    xr_save_read_compressed, xr_save_read_size_mismatch,
    xr_save_read_destination, xr_save_read_decode
};

struct xr_save_envelope {
    unsigned version, decoded_bytes, compressed_bytes;
    const unsigned char* compressed;
};

class xr_save_blob {
    xr_save_blob(const xr_save_blob&);
    xr_save_blob& operator=(const xr_save_blob&);
public:
    void* data;
    unsigned size;
    xr_save_blob();
    ~xr_save_blob();
    void clear();
};

// Envelope/codec validation only; the caller must validate the decoded save body.
xr_save_read_error xr_save_inspect(IReader&, unsigned budget, xr_save_envelope&);
xr_save_read_error xr_save_decode(IReader&, unsigned budget, xr_save_blob&);
const char* xr_save_error_name(xr_save_read_error);
