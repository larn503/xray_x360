#include "stdafx.h"
#include "alife_space.h"
#include "hit.h"
#include "ode_include.h"
#include "..\bone.h"
#include "../../xrNetServer/net_utils.h"
#include "xrMessages.h"
#include "Level.h"
#include "hit_packet_xbox.h"

SHit::SHit(float aPower,Fvector &adir,CObject *awho, u16 aelement, Fvector ap_in_bone_space, float aimpulse,  ALife::EHitType ahit_type, float aAP, bool AimBullet)
{
		power					=aPower									;
		dir						.set(adir)								;
		who						=awho									;
		if (awho)
			whoID				= awho->ID()							;
		else 
			whoID				= 0										;
		boneID					=aelement								;
		p_in_bone_space			.set(ap_in_bone_space)					;
		impulse					=aimpulse								;
		hit_type				=ahit_type								;
		ap						= aAP									;
		PACKET_TYPE				= 0										;
		BulletID				= 0										;
		SenderID				= 0										;
		aim_bullet				= AimBullet								;
}

SHit::SHit()
{
	invalidate();
}
void SHit::invalidate()
{
	Time					= 0;
	PACKET_TYPE				= 0;
	DestID					= 0;

	power					=-dInfinity								;
	dir						.set(-dInfinity,-dInfinity,-dInfinity)	;
	who						=NULL									;
	whoID					= 0;
	weaponID				= 0;

	boneID					=BI_NONE								;
	p_in_bone_space		.set(-dInfinity,-dInfinity,-dInfinity)	;

	impulse					=-dInfinity								;
	hit_type				=ALife::eHitTypeMax						;

	ap						= 0.0f;	
	BulletID				= 0;
	SenderID				= 0;
	aim_bullet				= false									;
}

bool SHit::is_valide() const
{
	return hit_type!=ALife::eHitTypeMax;
}

void	SHit::GenHeader				(u16 PacketType, u16 ID)
{
	DestID = ID;
	PACKET_TYPE = PacketType;
	Time = Level().timeServer();
};

static void read_hit_continuation(SHit& hit, NET_Packet& packet)
{
    packet.r_u16(hit.whoID);
    packet.r_u16(hit.weaponID);
    packet.r_dir(hit.dir);
    packet.r_float(hit.power);
    packet.r_u16(hit.boneID);
    packet.r_vec3(hit.p_in_bone_space);
    packet.r_float(hit.impulse);
    hit.aim_bullet=IsGameTypeSingle() && packet.r_u16()!=0;
    hit.hit_type=(ALife::EHitType)packet.r_u16();

    if (hit.hit_type == ALife::eHitTypeFireWound)
        packet.r_float(hit.ap);
    if (hit.PACKET_TYPE == GE_HIT_STATISTIC) {
        packet.r_u32(hit.BulletID);
        packet.r_u32(hit.SenderID);
    }
}

static void read_hit_packet(SHit& hit, NET_Packet& packet)
{
    u16 message_type;
    packet.r_begin(message_type);
    packet.r_u32(hit.Time);
    packet.r_u16(hit.PACKET_TYPE);
    packet.r_u16(hit.DestID);
    read_hit_continuation(hit,packet);
}

#ifdef _XBOX
void xr_read_hit_packet_xbox(SHit& hit, const NET_Packet& source)
{
    NET_Packet packet;
    packet.construct(source.B.data,source.B.count);
    read_hit_packet(hit,packet);
}

void xr_read_hit_continuation_xbox(SHit& hit, const NET_Packet& source)
{
    NET_Packet packet;
    packet.construct(source.B.data,source.B.count);
    packet.r_seek(source.r_pos);
    read_hit_continuation(hit,packet);
}
#else
void SHit::Read_Packet(NET_Packet packet)
{
    read_hit_packet(*this,packet);
}

void SHit::Read_Packet_Cont(NET_Packet packet)
{
    read_hit_continuation(*this,packet);
}
#endif

void SHit::Write_Packet_Cont		(NET_Packet	&Packet)
{
	Packet.w_u16		(whoID);
	Packet.w_u16		(weaponID);
	Packet.w_dir		(dir);
	Packet.w_float		(power);
	Packet.w_u16		(boneID);
	Packet.w_vec3		(p_in_bone_space);
	Packet.w_float		(impulse);
	if (IsGameTypeSingle())
		Packet.w_u16		(aim_bullet!=0);
	Packet.w_u16		(u16(hit_type&0xffff));	
	if (hit_type == ALife::eHitTypeFireWound)
	{
		Packet.w_float	(ap);
	}
	if (PACKET_TYPE == GE_HIT_STATISTIC)
	{
		Packet.w_u32(BulletID);
		Packet.w_u32(SenderID);
	}
}
void SHit::Write_Packet			(NET_Packet	&Packet)
{
	Packet.w_begin	(M_EVENT);
	Packet.w_u32		(Time);
	Packet.w_u16		(u16(PACKET_TYPE&0xffff));
	Packet.w_u16		(u16(DestID&0xffff));

	Write_Packet_Cont (Packet);	
};

#ifdef DEBUG
void SHit::_dump()
{
	Msg("SHit::_dump()---begin");
	Log("power=",power);
	Log("impulse=",impulse);
	Log("dir=",dir);
	Log("whoID=",whoID);
	Log("weaponID=",weaponID);
	Log("element=",boneID);
	Log("p_in_bone_space=",p_in_bone_space);
	Log("hit_type=",(int)hit_type);
	Log("ap=",ap);
	Msg("SHit::_dump()---end");
}
#endif
