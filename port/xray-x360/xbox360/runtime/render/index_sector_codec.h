#pragma once

namespace index_sector {

enum { bytes = 512, words = bytes / 2 };
typedef unsigned char Byte;

inline unsigned code(const Byte* input, unsigned& previous) {
    const unsigned index = input[0] | (static_cast<unsigned>(input[1]) << 8);
    const unsigned delta = (index - previous) & 65535u;
    previous = index;
    return ((delta << 1) ^ (0u - (delta >> 15))) & 65535u;
}

inline void restore(unsigned packed, unsigned& previous, Byte* output) {
    const unsigned delta = (packed >> 1) ^ (0u - (packed & 1));
    previous = (previous + delta) & 65535u;
    output[0] = static_cast<Byte>(previous);
    output[1] = static_cast<Byte>(previous >> 8);
}

// Zero means that the caller should keep the original sector.
inline unsigned encode_delta(const Byte* input, Byte* output, unsigned capacity) {
    unsigned previous = 0, used = 0;
    for (unsigned i = 0; i < words; ++i) {
        unsigned value = code(input + i * 2, previous);
        do {
            if (used == capacity) return 0;
            output[used++] = static_cast<Byte>((value & 127u) | (value >= 128 ? 128u : 0u));
            value >>= 7;
        } while (value);
    }
    return used;
}

inline bool decode_delta(const Byte* input, unsigned length, Byte* output) {
    unsigned previous = 0, used = 0;
    for (unsigned i = 0; i < words; ++i) {
        if (used == length) return false;
        unsigned value = input[used++];
        if (value >= 128) {
            if (used == length) return false;
            const unsigned next = input[used++];
            value = (value & 127u) | ((next & 127u) << 7);
            if (next >= 128) {
                if (used == length || input[used] > 3) return false;
                value |= static_cast<unsigned>(input[used++]) << 14;
            }
        }
        restore(value, previous, output + i * 2);
    }
    return used == length;
}

inline unsigned encode_blocks(const Byte* input, Byte* output, unsigned capacity) {
    unsigned previous = 0, used = 0;
    for (unsigned start = 0; start < words; start += 16) {
        unsigned values[16];
        unsigned bitsUsed = 0;
        for (unsigned i = 0; i < 16; ++i) {
            values[i] = code(input + (start + i) * 2, previous);
            bitsUsed |= values[i];
        }
        unsigned width = 0;
        for (; bitsUsed; bitsUsed >>= 1) ++width;
        if (1 + 2 * width > capacity - used) return 0;
        output[used++] = static_cast<Byte>(width);
        unsigned pending = 0, bits = 0;
        for (unsigned i = 0; i < 16; ++i) {
            pending |= values[i] << bits;
            bits += width;
            for (; bits >= 8; bits -= 8) {
                output[used++] = static_cast<Byte>(pending);
                pending >>= 8;
            }
        }
    }
    return used;
}

inline bool decode_blocks(const Byte* input, unsigned length, Byte* output) {
    unsigned previous = 0, used = 0;
    for (unsigned start = 0; start < words; start += 16) {
        if (used == length) return false;
        const unsigned width = input[used++];
        if (width > 16 || 2 * width > length - used) return false;
        const unsigned mask = (1u << width) - 1;
        unsigned pending = 0, bits = 0;
        for (unsigned i = 0; i < 16; ++i) {
            for (; bits < width; bits += 8)
                pending |= static_cast<unsigned>(input[used++]) << bits;
            restore(pending & mask, previous, output + (start + i) * 2);
            pending >>= width;
            bits -= width;
        }
    }
    return used == length;
}

} // namespace index_sector
