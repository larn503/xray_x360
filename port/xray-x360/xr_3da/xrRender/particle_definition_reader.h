#pragma once
#include "../../xrParticles/particle_action_reader.h"

// Private runtime views over immutable original PC bytes. No host-struct reads,
// allocation, renderer services or changes to generic IReader scalar methods.
namespace XrParticleDefinitions {
struct Span { const u8* data; u32 bytes; };
struct Frame { float tex[2]; u32 reserved[2]; s32 dimX, count; float speed; };
struct Ped {
    LPCSTR name, shader, texture;
    u32 maximum, flags;
    Span actions;
    Frame frame;
    float timeLimit, collision[3], velocity[3], rotation[3];
    bool hasRotation;
};
struct GroupItem {
    LPCSTR names[4];
    float time0, time1;
    u32 flags;
};
struct Pgd { LPCSTR name; u32 flags, count; float timeLimit; Span items; bool legacy; };
struct Library { Span effects, groups; u32 effectCount, groupCount; };

namespace detail {
inline bool fail(LPCSTR& error, LPCSTR reason) { error = reason; return false; }
inline bool header(Span input, u32& at, u32& id, Span& value, LPCSTR& error)
{
    if (at > input.bytes || input.bytes - at < 8)
        return fail(error, "definition_chunk_header");
    id = xr_read_le32(input.data + at);
    const u32 size = xr_read_le32(input.data + at + 4);
    at += 8;
    if (id & 0x80000000u) return fail(error, "definition_chunk_compressed");
    if (size > input.bytes - at) return fail(error, "definition_chunk_bounds");
    value.data = input.data + at; value.bytes = size;
    at += size;
    return true;
}
inline bool chunks(Span input, LPCSTR& error)
{
    if ((!input.data && input.bytes) || input.bytes > 0x7fffffffu)
        return fail(error, "definition_input_bounds");
    u32 at = 0;
    while (at < input.bytes) {
        const u32 previousEnd = at;
        u32 id; Span value;
        if (!header(input, at, id, value, error)) return false;
        // Objects have a small field table. Library sections use sequence()
        // instead, so the 1075-definition walk stays linear in definition count.
        u32 previous = 0;
        while (previous < previousEnd) {
            u32 other; Span ignored;
            if (!header(input, previous, other, ignored, error)) return false;
            if (other == id) return fail(error, "definition_duplicate_chunk");
        }
    }
    return true;
}
inline bool find(Span input, u32 key, Span& output)
{
    u32 at = 0; LPCSTR ignored = "unset";
    while (at < input.bytes) {
        u32 id; Span value;
        if (!header(input, at, id, value, ignored)) return false;
        if (id == key) { output = value; return true; }
    }
    return false;
}
inline bool exact(Span input, u32 key, u32 size, Span& output, LPCSTR& error)
{
    if (!find(input, key, output)) return fail(error, "definition_required_chunk");
    if (output.bytes != size) return fail(error, "definition_field_size");
    return true;
}
struct Cursor {
    Span input; u32 at;
    Cursor(Span source) : input(source), at(0) {}
    bool string(LPCSTR& value, bool nonempty, LPCSTR& error)
    {
        if (at >= input.bytes) return fail(error, "definition_string_bounds");
        const u8* first = input.data + at;
        const u8* end = static_cast<const u8*>(memchr(first, 0, input.bytes - at));
        if (!end || (nonempty && first == end))
            return fail(error, "definition_string");
        value = reinterpret_cast<LPCSTR>(first); at += u32(end - first) + 1;
        return true;
    }
    bool word(u32& value, LPCSTR& error)
    {
        if (input.bytes - at < 4) return fail(error, "definition_scalar_bounds");
        value = xr_read_le32(input.data + at); at += 4;
        return true;
    }
    bool real(float& value, LPCSTR& error)
    {
        u32 bits;
        if (!word(bits, error)) return false;
        if ((bits & 0x7f800000u) == 0x7f800000u)
            return fail(error, "definition_nonfinite");
        memcpy(&value, &bits, 4);
        return true;
    }
};
inline bool name(Span input, u32 key, LPCSTR& output, LPCSTR& error)
{
    Span value;
    if (!find(input, key, value)) return fail(error, "definition_required_chunk");
    Cursor cursor(value);
    if (!cursor.string(output, true, error)) return false;
    return cursor.at == value.bytes || fail(error, "definition_string_trailing");
}
inline bool floats(Span input, u32 key, float* output, u32 count, LPCSTR& error)
{
    Span value;
    if (!exact(input, key, count * 4, value, error)) return false;
    Cursor cursor(value);
    for (u32 i = 0; i < count; ++i) if (!cursor.real(output[i], error)) return false;
    return true;
}
inline bool item(Cursor& cursor, bool legacy, GroupItem& output, LPCSTR& error)
{
    GroupItem next; ZeroMemory(&next, sizeof(next));
    next.names[2] = next.names[3] = "";
    for (u32 i = 0; i < (legacy ? 4u : 2u); ++i)
        if (!cursor.string(next.names[i], i == 0, error)) return false;
    if (!cursor.real(next.time0, error) || !cursor.real(next.time1, error) ||
        !cursor.word(next.flags, error)) return false;
    output = next;
    return true;
}
}

inline bool ped(Span input, Ped& output, LPCSTR& error)
{
    if (!detail::chunks(input, error)) return false;
    Ped next; ZeroMemory(&next, sizeof(next)); Span field;
    if (!detail::exact(input, 1, 2, field, error)) return false;
    if (xr_read_le16(field.data) != 1) return detail::fail(error, "ped_version");
    if (!detail::name(input, 2, next.name, error) ||
        !detail::exact(input, 3, 4, field, error)) return false;
    next.maximum = xr_read_le32(field.data);
    // Genuine PAPI::Particle is 72 bytes (asserted by the actual loader).
    if (next.maximum > 0x7fffffffu || next.maximum > 0xffffffffu / 72)
        return detail::fail(error, "ped_particle_count");
    if (!detail::find(input, 4, next.actions))
        return detail::fail(error, "definition_required_chunk");
    XrParticleActions::View actions;
    if (!XrParticleActions::validate(next.actions.data, next.actions.bytes, actions, error)) return false;
    if (!detail::exact(input, 5, 4, field, error)) return false;
    next.flags = xr_read_le32(field.data);
    if (next.flags & 1) {
        if (!detail::find(input, 7, field)) return detail::fail(error, "definition_required_chunk");
        detail::Cursor sprite(field);
        if (!sprite.string(next.shader, false, error) || !sprite.string(next.texture, false, error)) return false;
        if (sprite.at != field.bytes) return detail::fail(error, "definition_string_trailing");
    }
    if (next.flags & (1u << 10)) {
        if (!detail::exact(input, 6, 28, field, error)) return false;
        detail::Cursor frame(field);
        u32 dim, count;
        if (!frame.real(next.frame.tex[0], error) || !frame.real(next.frame.tex[1], error) ||
            !frame.word(next.frame.reserved[0], error) || !frame.word(next.frame.reserved[1], error) ||
            !frame.word(dim, error) || !frame.word(count, error) || !frame.real(next.frame.speed, error)) return false;
        if (!dim || dim > 0x7fffffffu || !count || count > 0x7fffffffu)
            return detail::fail(error, "ped_frame_range");
        next.frame.dimX = s32(dim); next.frame.count = s32(count);
    }
    if ((next.flags & (1u << 14)) && !detail::floats(input, 8, &next.timeLimit, 1, error)) return false;
    if ((next.flags & (1u << 16)) && !detail::floats(input, 0x21, next.collision, 3, error)) return false;
    if ((next.flags & (1u << 18)) && !detail::floats(input, 0x22, next.velocity, 3, error)) return false;
    next.hasRotation = (next.flags & (1u << 15)) && detail::find(input, 0x25, field);
    if (next.hasRotation && !detail::floats(input, 0x25, next.rotation, 3, error)) return false;
    output = next; error = "ok";
    return true;
}

inline bool pgd(Span input, Pgd& output, LPCSTR& error)
{
    if (!detail::chunks(input, error)) return false;
    Pgd next; ZeroMemory(&next, sizeof(next)); Span field;
    if (!detail::exact(input, 1, 2, field, error)) return false;
    if (xr_read_le16(field.data) != 3) return detail::fail(error, "pgd_version");
    if (!detail::name(input, 2, next.name, error) ||
        !detail::exact(input, 3, 4, field, error)) return false;
    next.flags = xr_read_le32(field.data);
    next.legacy = detail::find(input, 4, next.items);
    if (!next.legacy && !detail::find(input, 7, next.items))
        return detail::fail(error, "definition_required_chunk");
    detail::Cursor cursor(next.items);
    if (!cursor.word(next.count, error)) return false;
    if (next.count > (next.items.bytes - 4) / (next.legacy ? 17u : 15u) ||
        next.count > 0xffffffffu / 4)
        return detail::fail(error, "pgd_item_count");
    for (u32 i = 0; i < next.count; ++i) {
        GroupItem item;
        if (!detail::item(cursor, next.legacy, item, error)) return false;
    }
    if (cursor.at != next.items.bytes) return detail::fail(error, "pgd_item_trailing");
    if (detail::find(input, 5, field) && !detail::floats(input, 5, &next.timeLimit, 1, error)) return false;
    output = next; error = "ok";
    return true;
}

inline bool item(const Pgd& group, u32& at, GroupItem& output, LPCSTR& error)
{
    if (at < 4 || at > group.items.bytes) return detail::fail(error, "pgd_item_cursor");
    detail::Cursor cursor(group.items); cursor.at = at;
    if (!detail::item(cursor, group.legacy, output, error)) return false;
    at = cursor.at; error = "ok";
    return true;
}

namespace detail {
inline bool sequence(Span input, bool effects, u32& count, LPCSTR& error)
{
    if ((!input.data && input.bytes) || input.bytes > 0x7fffffffu)
        return fail(error, "definition_input_bounds");
    u32 at = 0, total = 0;
    while (at < input.bytes) {
        u32 id; Span value;
        if (!header(input, at, id, value, error)) return false;
        if (id != total) return fail(error, "library_definition_sequence");
        if (effects) { Ped record; if (!ped(value, record, error)) return false; }
        else { Pgd record; if (!pgd(value, record, error)) return false; }
        ++total;
    }
    count = total;
    return true;
}
}

inline bool library(Span input, Library& output, LPCSTR& error)
{
    if (!detail::chunks(input, error)) return false;
    Span version; Library next; ZeroMemory(&next, sizeof(next));
    if (!detail::exact(input, 1, 2, version, error)) return false;
    if (xr_read_le16(version.data) != 1) return detail::fail(error, "library_version");
    if (!detail::find(input, 3, next.effects) || !detail::find(input, 4, next.groups))
        return detail::fail(error, "library_required_section");
    if (!detail::sequence(next.effects, true, next.effectCount, error) ||
        !detail::sequence(next.groups, false, next.groupCount, error)) return false;
    output = next; error = "ok";
    return true;
}

template<class View> inline bool reader(IReader& input, View& output, LPCSTR& error,
    bool (*decode)(Span, View&, LPCSTR&))
{
    if (input.tell() != 0 || input.length() < 0)
        return detail::fail(error, "definition_reader_position");
    Span bytes = { input.length() ? static_cast<const u8*>(input.pointer()) : NULL, u32(input.length()) };
    return decode(bytes, output, error);
}
}
