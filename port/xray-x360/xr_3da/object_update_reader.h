#pragma once
#include "../xrCore/xr_le_reader.h"
#include "../xrNetServer/NET_utils.h"

// Private views over immutable canonical update bytes. No object lookup,
// allocation or changes to the shared packet class/layout.
namespace XrObjectUpdates {
struct Frame { const u8* data; u32 bytes, count, begin, timeReceive; };
struct Record { const u8* data; u32 bytes, end; u16 id; };
inline bool fail(LPCSTR& error, LPCSTR reason) { error = reason; return false; }

inline bool record(const Frame& frame, u32 at, Record& output, LPCSTR& error)
{
    if ((!frame.data && frame.bytes) || frame.bytes > NET_PacketSizeLimit ||
        at > frame.bytes || frame.bytes - at < 3)
        return fail(error, "object_update_header");
    const u32 size = frame.data[at+2];
    if (size > frame.bytes - at - 3) return fail(error, "object_update_payload");
    Record next;
    next.id = xr_read_le16(frame.data + at);
    next.data = frame.data + at + 3; next.bytes = size; next.end = at + 3 + size;
    output = next; error = "ok";
    return true;
}

inline bool validate(const void* source, u32 bytes, Frame& output, LPCSTR& error)
{
    if ((!source && bytes) || bytes > NET_PacketSizeLimit)
        return fail(error, "object_update_buffer");
    Frame next = {static_cast<const u8*>(source), bytes, 0, 0, 0};
    u32 at = 0;
    while (at < bytes) {
        Record value;
        if (!record(next, at, value, error)) return false;
        at = value.end; ++next.count;
    }
    output = next; error = "ok";
    return true;
}

inline bool validate(const NET_Packet& packet, Frame& output, LPCSTR& error)
{
    if (packet.B.count > NET_PacketSizeLimit || packet.r_pos > packet.B.count)
        return fail(error, "object_update_packet_bounds");
    Frame next;
    if (!validate(packet.B.data + packet.r_pos, packet.B.count - packet.r_pos, next, error)) return false;
    next.begin = packet.r_pos; next.timeReceive = packet.timeReceive;
    output = next;
    return true;
}

inline bool stage(const Frame& frame, u32 at, NET_Packet& packet, Record& output, LPCSTR& error)
{
    Record next;
    if (!record(frame, at, next, error)) return false;
    // Output must not overwrite the immutable frame, including packet metadata.
    const uintptr_t a = reinterpret_cast<uintptr_t>(frame.data);
    const uintptr_t b = reinterpret_cast<uintptr_t>(&packet);
    if (a <= b ? b - a < frame.bytes : a - b < sizeof(packet))
        return fail(error, "object_update_output_overlap");
    packet.construct(next.data, next.bytes);
    packet.r_pos = 0;
    packet.timeReceive = frame.timeReceive;
    output = next; error = "ok";
    return true;
}
}
