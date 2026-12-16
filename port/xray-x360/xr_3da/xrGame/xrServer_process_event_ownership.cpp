#include "stdafx.h"
#ifdef _XBOX
#include "ownership_event_reader.h"
#endif
#include "xrserver.h"
#include "xrserver_objects.h"

void ReplaceOwnershipHeader	(NET_Packet& P)
{
	//способ очень грубый, но на данный момент иного выбора нет. Заранее приношу извинения
#ifdef _XBOX
    LPCSTR error="unset";
    R_ASSERT3(XrOwnershipEvents::replace_forced(P,error), "Native ownership event rewrite", error);
#else
	u16 NewType = GE_OWNERSHIP_TAKE;
	CopyMemory(&P.B.data[6],&NewType,2);
#endif
};

void xrServer::Process_event_ownership(NET_Packet& P, ClientID sender, u32 time, u16 ID, BOOL bForced)
{
#ifdef _XBOX
    XrOwnershipEvents::Ownership event; LPCSTR event_error="unset";
    R_ASSERT3(XrOwnershipEvents::ownership(P,event,event_error), "Native ownership envelope", event_error);
    R_ASSERT2(P.r_tell()==10 && event.header.destination==ID && event.header.timestamp==time,
        "Native ownership dispatch header mismatch");
    R_ASSERT2(bForced ? event.header.type==GE_OWNERSHIP_TAKE_MP_FORCED :
        (event.header.type==GE_OWNERSHIP_TAKE || event.header.type==GE_TRADE_BUY),
        "Native ownership dispatch type mismatch");
#endif
	u32 MODE			= net_flags(TRUE,TRUE, FALSE, TRUE);

	u16					id_parent=ID,id_entity;
	P.r_u16				(id_entity);
	CSE_Abstract*		e_parent	= game->get_entity_from_eid	(id_parent);
	CSE_Abstract*		e_entity	= game->get_entity_from_eid	(id_entity);

	#ifdef DEBUG
	Msg("sv ownership id_parent %s id_entity %s [%d]",ent_name_safe(id_parent).c_str(), ent_name_safe(id_entity).c_str(), Device.dwFrame);
	#endif

	if(!e_entity)		return;
	R_ASSERT			(/*e_entity &&*/ e_parent);
	if (0xffff != e_entity->ID_Parent)
	{
		Msg("sv !ownership (entity already has parent) new_parent %s id_parent %s id_entity %s [%d]",ent_name_safe(e_entity->ID_Parent).c_str(), ent_name_safe(id_parent).c_str(), ent_name_safe(id_entity).c_str(), Device.dwFrame);
		return;
	}

	xrClientData*		c_parent		= e_parent->owner;
	xrClientData*		c_entity		= e_entity->owner;
	xrClientData*		c_from			= ID_to_client	(sender);

	if ( (GetServerClient() != c_from) && (c_parent != c_from) )
	{
		// trust only ServerClient or new_ownerClient
		return;
	}

	// Game allows ownership of entity
	if (game->OnTouch	(id_parent,id_entity, bForced))
	{

		// Perform migration if needed
		if (c_parent != c_entity)		PerformMigration(e_entity,c_entity,c_parent);

		// Rebuild parentness
		e_entity->ID_Parent			= id_parent;
		e_parent->children.push_back(id_entity);

		if (bForced)
		{
			ReplaceOwnershipHeader(P);
		}
		// Signal to everyone (including sender)
		SendBroadcast		(BroadcastCID,P,MODE);
	}

}
