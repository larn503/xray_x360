////////////////////////////////////////////////////////////////////////////
//	Module 		: server_entity_wrapper.cpp
//	Created 	: 16.10.2004
//  Modified 	: 16.10.2004
//	Author		: Dmitriy Iassenev
//	Description : Server entity wrapper
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "../../xrCore/xr_le_reader.h"
#include "xrServer_Objects_ALife_Items.h"
#endif
#include "server_entity_wrapper.h"
#include "xrServer_Objects.h"
#include "xrmessages.h"
#include "../../xrNetServer/net_utils.h"

#ifdef AI_COMPILER
#	include "factory_api.h"
#endif

struct ISE_Abstract;
#ifdef _XBOX
namespace {
    const NET_Packet* activePacket;
    const char* activeSection;
    const char* activePhase;
    unsigned vertexOrdinal;
}
extern "C" void xr_append_spawn_context(char* text,size_t capacity){
    if(!activePacket)return;
    char message[256];
    sprintf_s(message,"SPAWN_CURSOR vertex=%u section=%.63s phase=%s cursor=%u size=%u\n",
        vertexOrdinal-1,activeSection,activePhase,activePacket->r_pos,activePacket->B.count);
    strcat_s(text,capacity,message);
}
#endif

CServerEntityWrapper::~CServerEntityWrapper	()
{
	F_entity_Destroy		(m_object);
}

void CServerEntityWrapper::save				(IWriter &stream)
{
	NET_Packet				net_packet;

	// Spawn
	stream.open_chunk		(0);

	m_object->Spawn_Write	(net_packet,TRUE);
	stream.w_u16			(u16(net_packet.B.count));
	stream.w				(net_packet.B.data,net_packet.B.count);
	
	stream.close_chunk		();

	// Update
	stream.open_chunk		(1);

	net_packet.w_begin		(M_UPDATE);
	m_object->UPDATE_Write	(net_packet);
	stream.w_u16			(u16(net_packet.B.count));
	stream.w				(net_packet.B.data,net_packet.B.count);

//	u16						ID;
//	net_packet.r_begin		(ID);
//	VERIFY					(ID==M_UPDATE);
//	m_object->UPDATE_Read	(net_packet);
	
	stream.close_chunk		();
}

void CServerEntityWrapper::load				(IReader &stream)
{
	NET_Packet				net_packet;
	u16						ID;
	IReader					*chunk;
	
	chunk					= stream.open_chunk(0);

#ifdef _XBOX
    R_ASSERT2(chunk && chunk->elapsed()>=2,"Missing spawn packet extent");
    u8 lengthBytes[2];
    chunk->r(lengthBytes,2);
    net_packet.B.count=xr_read_le16(lengthBytes);
    R_ASSERT2(net_packet.B.count>=2 && net_packet.B.count<=sizeof(net_packet.B.data) &&
        net_packet.B.count==u32(chunk->elapsed()),"Invalid spawn packet length");
#else
	net_packet.B.count		= chunk->r_u16();
#endif
	chunk->r				(net_packet.B.data,net_packet.B.count);

	chunk->close			();

	net_packet.r_begin		(ID);
	R_ASSERT2				(M_SPAWN == ID,"Invalid packet ID (!= M_SPAWN)!");

	string64				s_name;
	net_packet.r_stringZ	(s_name);
	
#ifdef _XBOX
    ++vertexOrdinal;activeSection=s_name;activePhase="create";activePacket=&net_packet;
    m_object=F_entity_Create(s_name);
#else
	m_object				= F_entity_Create(s_name);
#endif

	R_ASSERT3				(m_object,"Can't create entity.",s_name);
#ifdef _XBOX
    activePhase="spawn";
    R_ASSERT2(m_object->Spawn_Read(net_packet),"Rejected original entity spawn");
    activePhase="update";
#else
	m_object->Spawn_Read	(net_packet);
#endif
	
	chunk					= stream.open_chunk(1);
	
#ifdef _XBOX
    R_ASSERT2(chunk && chunk->elapsed()>=2,"Missing spawn packet extent");
    chunk->r(lengthBytes,2);
    net_packet.B.count=xr_read_le16(lengthBytes);
    R_ASSERT2(net_packet.B.count>=2 && net_packet.B.count<=sizeof(net_packet.B.data) &&
        net_packet.B.count==u32(chunk->elapsed()),"Invalid spawn packet length");
#else
	net_packet.B.count		= chunk->r_u16();
#endif
	chunk->r				(net_packet.B.data,net_packet.B.count);
	
	chunk->close			();

	net_packet.r_begin		(ID);
	R_ASSERT2				(M_UPDATE == ID,"Invalid packet ID (!= M_UPDATE)!");
#ifdef _XBOX
    // all.spawn stores the x86 item's physics byte immediately after M_UPDATE.
    // Live packets use the native shared client/server mask on this port.
    if(m_object->cast_inventory_item()){
        const u32 pos=net_packet.r_tell();
        R_ASSERT2(pos<net_packet.B.count,"Missing inventory update header");
        const u8 disk=net_packet.B.data[pos];
        CSE_ALifeInventoryItem::mask_num_items item;
        item.common=0;
        item.num_items=disk&31;
        item.mask=disk>>5;
        net_packet.B.data[pos]=item.common;
    }
    m_object->UPDATE_Read(net_packet);
    activePacket=NULL;activeSection=NULL;activePhase=NULL;
#else
	m_object->UPDATE_Read	(net_packet);
#endif
}

void CServerEntityWrapper::save_update		(IWriter &stream)
{
//	NET_Packet				net_packet;
//	net_packet.w_begin		(M_UPDATE);
//	m_object->save_update	(net_packet);
//	stream.w_u16			(u16(net_packet.B.count));
//	stream.w				(net_packet.B.data,net_packet.B.count);
}

void CServerEntityWrapper::load_update		(IReader &stream)
{
//	NET_Packet				net_packet;
//	u16						ID;
//
//	net_packet.B.count		= stream.r_u16();
//	stream.r				(net_packet.B.data,net_packet.B.count);
//
//	net_packet.r_begin		(ID);
//	R_ASSERT2				(M_UPDATE == ID,"Invalid packet ID (!= M_UPDATE)!");
//	m_object->load_update	(net_packet);
}
