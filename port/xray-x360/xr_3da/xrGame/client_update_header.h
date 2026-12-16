#pragma once
#include "../../xrCore/xr_le_reader.h"
#include "../../xrNetServer/NET_utils.h"

namespace XrClientUpdates {
struct Header { u16 id; u32 ping, payloadBytes; const u8* payload; };
inline bool header(const NET_Packet& packet, Header& output, LPCSTR& error)
{
    if (packet.B.count > NET_PacketSizeLimit || packet.r_pos > packet.B.count ||
        packet.B.count - packet.r_pos < 6) {
        error = "client_update_header_bounds"; return false;
    }
    const u8* data = packet.B.data + packet.r_pos;
    Header next; ZeroMemory(&next, sizeof(next));
    next.id = xr_read_le16(data); next.ping = xr_read_le32(data+2);
    next.payload = data+6; next.payloadBytes = packet.B.count-packet.r_pos-6;
    output = next; error = "ok";
    return true;
}
inline bool patch_ping(NET_Packet& packet, u32 ping, LPCSTR& error)
{
    Header checked;
    if (!header(packet, checked, error)) return false;
    // w_seek is an opaque byte patch, not a typed scalar encoder.
    u8 bytes[4];
    for (u32 i = 0; i < 4; ++i) bytes[i] = u8(ping >> (i*8));
    memcpy(packet.B.data + packet.r_pos + 2, bytes, 4);
    error = "ok";
    return true;
}
}
