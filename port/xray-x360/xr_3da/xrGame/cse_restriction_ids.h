#pragma once
#include "../../xrCore/xr_le_reader.h"
#include "../../xrNetServer/NET_utils.h"

// Only the paired Creature STATE restriction vectors, not generic object_broker.
namespace XrCseRestrictionIds {
typedef char require_id16[(sizeof(u16)==2)?1:-1];
enum { capacity=8192 };
struct Span { u32 out_at,out_count,in_at,in_count,end; };

inline bool inspect(const NET_Packet& packet,Span& output,LPCSTR& reason)
{
    if(packet.B.count>capacity || packet.r_pos>packet.B.count) {
        reason="ids_packet_extent"; return false;
    }
    const u8* data=packet.B.data;
    const u32 length=packet.B.count;
    u32 at=packet.r_pos;
    Span next;
    if(length-at<4) { reason="ids_out_count"; return false; }
    next.out_count=xr_read_le32(data+at); at+=4; next.out_at=at;
    if(next.out_count>(length-at)/2) { reason="ids_out_bounds"; return false; }
    at+=next.out_count*2;
    if(length-at<4) { reason="ids_in_count"; return false; }
    next.in_count=xr_read_le32(data+at); at+=4; next.in_at=at;
    if(next.in_count>(length-at)/2) { reason="ids_in_bounds"; return false; }
    at+=next.in_count*2; next.end=at;
    output=next; reason="ok"; return true;
}
inline bool read_pair(NET_Packet& packet,xr_vector<u16>& out,xr_vector<u16>& in,LPCSTR& reason)
{
    if(&out==&in) { reason="ids_destination_alias"; return false; }
    Span span;
    if(!inspect(packet,span,reason)) return false;
    xr_vector<u16> next_out,next_in;
    next_out.reserve(span.out_count); next_in.reserve(span.in_count);
    u32 i;
    for(i=0;i<span.out_count;++i) next_out.push_back(xr_read_le16(packet.B.data+span.out_at+i*2));
    for(i=0;i<span.in_count;++i) next_in.push_back(xr_read_le16(packet.B.data+span.in_at+i*2));
    out.swap(next_out); in.swap(next_in);
    packet.r_advance(span.end-packet.r_pos);
    reason="ok"; return true;
}
inline bool write_pair(NET_Packet& packet,const xr_vector<u16>& out,const xr_vector<u16>& in,LPCSTR& reason)
{
    if(packet.B.count>capacity) { reason="ids_packet_extent"; return false; }
    // NET_Packet::w keeps count strictly below its fixed buffer size.
    if(packet.B.count>=capacity-1) { reason="ids_write_capacity"; return false; }
    const u32 remaining=capacity-1-packet.B.count;
    if(remaining<8) { reason="ids_write_capacity"; return false; }
    const u32 ids=(remaining-8)/2;
    if(out.size()>ids || in.size()>ids-out.size()) { reason="ids_write_capacity"; return false; }
    packet.w_u32(u32(out.size()));
    for(u32 i=0;i<out.size();++i) packet.w_u16(out[i]);
    packet.w_u32(u32(in.size()));
    for(u32 i=0;i<in.size();++i) packet.w_u16(in[i]);
    reason="ok"; return true;
}
}
