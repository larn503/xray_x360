#pragma once
#include "../../xrCore/xr_le_reader.h"
#include "../../xrNetServer/NET_utils.h"

// Canonical GAME_SINGLE update emitted by CActor::net_Export and the matching
// server actor UPDATE_Write. No physical-state suppression: the original SP
// writer itself emits zero sync items. Spawn/save/event formats are different.
namespace XrActorUpdates {
enum { single_bytes = 61 };
struct Single {
    float health, position[3], angles[4], magnitude[2], radiation;
    u32 timestamp;
    u16 movement, direction[2];
    u8 flags, team, squad, group, slot;
};
inline bool fail(LPCSTR& error, LPCSTR reason) { error = reason; return false; }
inline bool real(const u8* data, float& output, LPCSTR& error)
{
    const u32 value = xr_read_le32(data);
    if ((value & 0x7f800000u) == 0x7f800000u) return fail(error, "actor_update_nonfinite");
    memcpy(&output, &value, 4); return true;
}
inline bool single(const void* source, u32 bytes, u32 slots, Single& output, LPCSTR& error)
{
    if (!source || bytes != single_bytes) return fail(error, "actor_update_size");
    const u8* data = static_cast<const u8*>(source);
    if (xr_read_le16(data+59)) return fail(error, "actor_update_sp_sync_items");
    if (data[58] != 0xff && data[58] >= slots) return fail(error, "actor_update_slot");
    Single next; ZeroMemory(&next, sizeof(next));
    if (!real(data, next.health, error)) return false;
    for (u32 i = 0; i < 3; ++i) if (!real(data+9+i*4, next.position[i], error)) return false;
    for (u32 i = 0; i < 4; ++i) if (!real(data+21+i*4, next.angles[i], error)) return false;
    if (!real(data+44, next.magnitude[0], error) || !real(data+50, next.magnitude[1], error) ||
        !real(data+54, next.radiation, error)) return false;
    next.timestamp = xr_read_le32(data+4); next.flags = data[8];
    next.team = data[37]; next.squad = data[38]; next.group = data[39];
    next.movement = xr_read_le16(data+40);
    next.direction[0] = xr_read_le16(data+42); next.direction[1] = xr_read_le16(data+48);
    next.slot = data[58]; output = next; error = "ok";
    return true;
}
inline bool single(const NET_Packet& packet, u32 slots, Single& output, LPCSTR& error)
{
    if (packet.B.count > NET_PacketSizeLimit || packet.r_pos > packet.B.count)
        return fail(error, "actor_update_packet_bounds");
    return single(packet.B.data+packet.r_pos, packet.B.count-packet.r_pos, slots, output, error);
}
}
