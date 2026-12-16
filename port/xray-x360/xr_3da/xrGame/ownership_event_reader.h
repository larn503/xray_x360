#pragma once
#include "../../xrCore/xr_le_reader.h"
#include "../../xrNetServer/NET_utils.h"
#include "xrMessages.h"

namespace XrOwnershipEvents {
struct Header { u32 timestamp, payloadBytes; u16 type, destination; const u8* payload; };
struct Ownership { Header header; u16 child; };
inline bool fail(LPCSTR& error, LPCSTR reason) { error=reason; return false; }
inline bool is_ownership(u16 type)
{ return type==GE_OWNERSHIP_TAKE || type==GE_TRADE_BUY || type==GE_OWNERSHIP_TAKE_MP_FORCED; }
inline bool header(const NET_Packet& packet, Header& output, LPCSTR& error)
{
    if (packet.B.count>NET_PacketSizeLimit || packet.r_pos>packet.B.count || packet.B.count<10)
        return fail(error,"event_header_bounds");
    if (xr_read_le16(packet.B.data)!=M_EVENT) return fail(error,"event_message_type");
    Header next; ZeroMemory(&next,sizeof(next));
    next.timestamp=xr_read_le32(packet.B.data+2); next.type=xr_read_le16(packet.B.data+6);
    next.destination=xr_read_le16(packet.B.data+8);
    next.payload=packet.B.data+10; next.payloadBytes=packet.B.count-10;
    output=next; error="ok"; return true;
}
inline bool ownership(const NET_Packet& packet, Ownership& output, LPCSTR& error)
{
    Ownership next; ZeroMemory(&next,sizeof(next));
    if (!header(packet,next.header,error)) return false;
    if (!is_ownership(next.header.type)) return fail(error,"ownership_event_type");
    if (next.header.payloadBytes<2) return fail(error,"ownership_child_bounds");
    next.child=xr_read_le16(next.header.payload); output=next; error="ok"; return true;
}
inline bool replace_forced(NET_Packet& packet, LPCSTR& error)
{
    Ownership checked;
    if (!ownership(packet,checked,error)) return false;
    if (checked.header.type!=GE_OWNERSHIP_TAKE_MP_FORCED) return fail(error,"ownership_not_forced");
    const u16 type=GE_OWNERSHIP_TAKE;
    packet.B.data[6]=u8(type); packet.B.data[7]=u8(type>>8);
    error="ok"; return true;
}
}
