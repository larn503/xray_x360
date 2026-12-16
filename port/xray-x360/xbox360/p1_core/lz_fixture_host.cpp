#include "lzhuf_probe_shim.h"
#define XRCORE_API
#include "../../xrCore/lzhuf.h"

int main(int argc, char** argv)
{
    if (argc != 3) return 2;
    u8 original[191];
    for (unsigned i = 0; i < sizeof(original); ++i)
        original[i] = static_cast<u8>(i < 48 ? i * 7 + 3 : 'A' + i % 5);

    u8* compressed = 0;
    unsigned compressed_size = 0;
    _compressLZ(&compressed, &compressed_size, original, sizeof(original));
    if (!compressed || compressed_size <= 4) return 3;
    u8* decoded = 0;
    unsigned decoded_size = 0;
    _decompressLZ(&decoded, &decoded_size, compressed, compressed_size);
    const bool roundtrip = decoded && decoded_size == sizeof(original) &&
        memcmp(decoded, original, sizeof(original)) == 0;
    free(decoded);
    if (!roundtrip) { free(compressed); return 6; }

    FILE* encoded = 0;
    FILE* plain = 0;
    if (fopen_s(&encoded, argv[1], "wb") != 0 ||
        fopen_s(&plain, argv[2], "wb") != 0) {
        if (encoded) fclose(encoded);
        if (plain) fclose(plain);
        free(compressed);
        return 4;
    }
    const bool written = fwrite(compressed, 1, compressed_size, encoded) ==
            compressed_size &&
        fwrite(original, 1, sizeof(original), plain) == sizeof(original);
    fclose(encoded);
    fclose(plain);
    free(compressed);
    return written ? 0 : 5;
}
