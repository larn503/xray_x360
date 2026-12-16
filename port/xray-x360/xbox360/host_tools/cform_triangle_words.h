// In-memory candidate for static CFORM. Inputs are already native-endian.
#pragma once
namespace cform_words {
struct Triangle { unsigned index[3], attributes; };
struct Packed { unsigned anchor_attributes, offsets; };
struct FarPair { unsigned second, third; };
typedef char require_word_sizes[sizeof(Packed)==8 && sizeof(FarPair)==8 && sizeof(Triangle)==16 ? 1 : -1];

inline bool needs_pair(const Triangle& t)
{
    const int b = int(t.index[1]) - int(t.index[0]);
    const int c = int(t.index[2]) - int(t.index[0]);
    return b < -32768 || b > 32767 || c < -16384 || c > 16383;
}

// The caller checks the 21-bit vertex and 11-bit dictionary limits before encoding.
inline Packed encode(const Triangle& t, unsigned dictionary_id, unsigned pair_id)
{
    Packed p;
    p.anchor_attributes = t.index[0] | (dictionary_id << 21);
    if (needs_pair(t))
        p.offsets = 0x80000000u | pair_id;
    else {
        const unsigned b = t.index[1] - t.index[0], c = t.index[2] - t.index[0];
        p.offsets = (b & 65535u) | ((c & 32767u) << 16);
    }
    return p;
}

inline Triangle read(Packed p, const unsigned* words, const FarPair* pairs)
{
    Triangle t;
    const unsigned a = p.anchor_attributes & 0x1fffffu;
    t.index[0] = a;
    t.attributes = words[p.anchor_attributes >> 21];
    if (p.offsets & 0x80000000u) {
        const FarPair& f = pairs[p.offsets & 0x7fffffffu];
        t.index[1] = f.second;
        t.index[2] = f.third;
    } else {
        t.index[1] = a + (((p.offsets & 65535u) ^ 32768u) - 32768u);
        t.index[2] = a + (((p.offsets >> 16) ^ 16384u) - 16384u);
    }
    return t;
}
}
