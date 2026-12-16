#include "stdafx.h"

#ifdef _XBOX
#include "lzhuf.h"
#include <io.h>

// This cap applies only to the legacy signed-file helpers. Archive assets
// have a separate policy and large files must use a streaming path.
static const unsigned XRAY_XBOX_MAX_LEGACY_LZ_FILE = 16u * 1024u * 1024u;

unsigned _writeLZ(int file, void* source, unsigned size)
{
    if (!size || size > XRAY_XBOX_MAX_LEGACY_LZ_FILE || !source) return 0;
    u8* encoded = 0;
    unsigned encoded_size = 0;
    _compressLZ(&encoded, &encoded_size, source, size);
    if (!encoded || !encoded_size || encoded_size > XRAY_XBOX_MAX_LEGACY_LZ_FILE) {
        xr_free(encoded);
        return 0;
    }
    unsigned done = 0;
    while (done < encoded_size) {
        unsigned count = encoded_size - done;
        if (count > 1024u * 1024u) count = 1024u * 1024u;
        const int written = _write(file, encoded + done, count);
        if (written <= 0 || static_cast<unsigned>(written) > count) break;
        done += static_cast<unsigned>(written);
    }
    xr_free(encoded);
    return done == encoded_size ? encoded_size : 0;
}

unsigned _readLZ(int file, void*& destination, unsigned size)
{
    destination = 0;
    if (size < 5 || size > XRAY_XBOX_MAX_LEGACY_LZ_FILE) return 0;
    u8* encoded = static_cast<u8*>(xr_malloc(size));
    if (!encoded) return 0;
    unsigned done = 0;
    while (done < size) {
        unsigned count = size - done;
        if (count > 1024u * 1024u) count = 1024u * 1024u;
        const int read = _read(file, encoded + done, count);
        if (read <= 0 || static_cast<unsigned>(read) > count) break;
        done += static_cast<unsigned>(read);
    }
    u8* decoded = 0;
    unsigned decoded_size = 0;
    const bool ok = done == size && xr_decompress_lz_bounded(&decoded,
        &decoded_size, encoded, size, XRAY_XBOX_MAX_LEGACY_LZ_FILE);
    xr_free(encoded);
    if (!ok) return 0;
    destination = decoded;
    return decoded_size;
}
#endif
