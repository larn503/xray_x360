#pragma once

#ifdef _XBOX
class NET_Packet;
struct SHit;

// XDK mispasses the packed NET_Packet by value when it crosses the register/stack split.
// Read using an independent cursor while leaving the source packet untouched.
void xr_read_hit_packet_xbox(SHit& hit, const NET_Packet& source);
void xr_read_hit_continuation_xbox(SHit& hit, const NET_Packet& source);
#endif
