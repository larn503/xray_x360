#pragma once
#include "../xrCore/xr_le_reader.h"

// Original compiled PAPI streams contain only the explicitly described scalar
// fields below. They are not host structs or arbitrary blocks to byte-swap.
namespace XrParticleActions {
struct View { const u8* data; u32 bytes, count; };

inline const char* fields(u32 type)
{
    // D=pDomain68, v=float3, f=float32, b=BOOL32, s=bounded signed octaves.
    switch (type) {
    case 0: case 1: return "Dfff";
    case 3: return "b";
    case 4: return "vff";
    case 5: return "vfffff";
    case 6: case 7: case 11: return "fff";
    case 8: return "v";
    case 9: return "vDfff";
    case 10: return "fb";
    case 12: return "";
    case 13: case 29: return "vvfff";
    case 14: case 31: return "vfff";
    case 15: case 16: case 17: return "D";
    case 18: return "f";
    case 19: case 20: return "bD";
    case 21: return "DDDDDffffvf";
    case 22: return "ff";
    case 23: return "vff";
    case 24: return "vv";
    case 25: case 26: case 27: case 28: return "vf";
    case 30: return "fsffv";
    default: return NULL;
    }
}

inline u32 domain_used_words(u32 type)
{
    // Bit i describes serialized word i (word0 is the domain enum).
    switch (type) {
    case 0: return 0x0000e;
    case 1: case 4: return 0x0007e;
    case 2: case 10: return 0x1bffe;
    case 3: return 0x0207e;
    case 5: return 0x1e00e;
    case 6: case 7: return 0x1fffe;
    case 8: return 0x1600e;
    case 9: return 0x0fffe;
    default: return 0;
    }
}

namespace detail {
struct Cursor {
    const u8* data; u8* native; u32 bytes, at; LPCSTR& error;
    Cursor(const void* input, u32 size, void* output, LPCSTR& reason)
        : data(static_cast<const u8*>(input)), native(static_cast<u8*>(output)),
          bytes(size), at(0), error(reason) {}
    bool word(u32& value, bool finite = false)
    {
        if (bytes - at < 4) { error = "action_field_bounds"; return false; }
        value = xr_read_le32(data + at);
        if (finite && (value & 0x7f800000u) == 0x7f800000u) {
            error = "action_nonfinite"; return false;
        }
        if (native) memcpy(native + at, &value, 4);
        at += 4;
        return true;
    }
    bool domain()
    {
        u32 type, value;
        if (!word(type)) return false;
        const u32 used = domain_used_words(type);
        if (!used) { error = "action_domain_type"; return false; }
        for (u32 i = 1; i < 17; ++i)
            if (!word(value, (used & (1u << i)) != 0)) return false;
        return true;
    }
};

inline bool walk(const void* source, u32 bytes, void* native, u32& count, LPCSTR& error)
{
    error = "action_stream_bounds";
    if ((!source && bytes) || (bytes & 3)) return false;
    if (!bytes) { count = 0; error = "ok"; return true; }
    Cursor cursor(source, bytes, native, error);
    u32 total, value;
    if (!cursor.word(total)) return false;
    if (total > (bytes - 4) / 12) { error = "action_count"; return false; }
    for (u32 i = 0; i < total; ++i) {
        u32 type, repeated;
        if (!cursor.word(type)) return false;
        const char* layout = fields(type);
        if (!layout) { error = "action_factory_type"; return false; }
        if (!cursor.word(value) || !cursor.word(repeated)) return false;
        if (type != repeated) { error = "action_repeated_type"; return false; }
        for (; *layout; ++layout) {
            if (*layout == 'D') { if (!cursor.domain()) return false; }
            else if (*layout == 'v') {
                for (u32 k = 0; k < 3; ++k) if (!cursor.word(value, true)) return false;
            } else {
                if (!cursor.word(value, *layout == 'f')) return false;
                if (*layout == 'b' && value > 1) { error = "action_bool"; return false; }
                if (*layout == 's' && value > 32) { error = "action_octaves"; return false; }
            }
        }
    }
    if (cursor.at != bytes) { error = "action_trailing_bytes"; return false; }
    count = total; error = "ok";
    return true;
}
}

inline bool validate(const void* source, u32 bytes, View& output, LPCSTR& error)
{
    u32 count;
    if (!detail::walk(source, bytes, NULL, count, error)) return false;
    View next = {static_cast<const u8*>(source), bytes, count};
    output = next;
    return true;
}

inline bool validate(IReader& reader, View& output, LPCSTR& error)
{
    if (reader.tell() != 0 || reader.length() < 0) {
        error = "action_reader_position"; return false;
    }
    return validate(reader.length() ? reader.pointer() : NULL, u32(reader.length()), output, error);
}

inline bool convert(const void* source, u32 bytes, void* native, u32 capacity, LPCSTR& error)
{
    View checked;
    if (!validate(source, bytes, checked, error)) return false;
    if ((!native && bytes) || capacity < bytes) { error = "action_output_bounds"; return false; }
    if (bytes) {
        const uintptr_t a = reinterpret_cast<uintptr_t>(source), b = reinterpret_cast<uintptr_t>(native);
        if ((a <= b ? b - a : a - b) < bytes) { error = "action_output_overlap"; return false; }
    }
    // Source is immutable throughout validation and this descriptor-directed pass.
    u32 count;
    return detail::walk(source, bytes, native, count, error);
}
}
