#include "stdafx.h"
#include "xrServer.h"
#include "xrServer_Objects.h"
#ifdef _XBOX
#include "../object_update_reader.h"
#include "actor_update_reader.h"
#include "xrServer_Objects_ALife_Monsters.h"
#endif

int	g_Dump_Update_Read = 0;

void xrServer::Process_update(NET_Packet& P, ClientID sender)
{
#ifdef _XBOX
    xrClientData* client = ID_to_client(sender);
    R_ASSERT2(client, "Native Process_update client missing");
    R_ASSERT2(client->flags.bLocal, "Native Process_update requires local client");
    XrObjectUpdates::Frame frame; LPCSTR error = "unset";
    R_ASSERT3(XrObjectUpdates::validate(P, frame, error), "Native server update table", error);
    if (frame.count) R_ASSERT2(game, "Native server update game state missing");
    const bool single = game && game->Type() == GAME_SINGLE;
    // Read-only semantic pass over every required Actor row, before ANY ready
    // flag or entity callback. The local server owns map/packet lifetime here.
    if (single) {
        u32 checked = 0;
        while (checked < frame.bytes) {
            XrObjectUpdates::Record value;
            R_ASSERT3(XrObjectUpdates::record(frame, checked, value, error), "Native server update record", error);
            CSE_Abstract* entity = ID_to_entity(value.id);
            if (entity && smart_cast<CSE_ALifeCreatureActor*>(entity)) {
                XrActorUpdates::Single actor;
                R_ASSERT3(XrActorUpdates::single(value.data, value.bytes, 256, actor, error),
                    "Native server Actor update rejected before mutation", error);
            }
            checked = value.end;
        }
    }
    if (g_Dump_Update_Read) Msg("---- native UPDATE_Read records=%u ---", frame.count);
    NET_Packet bounded;
    u32 at = 0;
    while (at < frame.bytes) {
        XrObjectUpdates::Record value;
        R_ASSERT3(XrObjectUpdates::stage(frame, at, bounded, value, error), "Native server update staging", error);
        CSE_Abstract* entity = ID_to_entity(value.id);
        if (entity) {
            entity->net_Ready = TRUE;
            entity->UPDATE_Read(bounded);
            if (bounded.r_tell() != value.bytes) {
                Msg("! Native server update size: id=%u expected=%u consumed=%u", u32(value.id), value.bytes, bounded.r_tell());
                R_ASSERT3(false, "Native server update consumption mismatch", entity->name());
            }
            if (g_Dump_Update_Read) Msg("* %s : %u - %u", entity->name(), value.bytes, bounded.r_tell());
        } else {
            Msg("! Native server update skipped unknown id=%u bytes=%u", u32(value.id), value.bytes);
        }
        at = value.end;
        P.r_seek(frame.begin + at);
    }
    if (g_Dump_Update_Read) Msg("--------------------");
#else
	xrClientData* CL		= ID_to_client(sender);
	R_ASSERT2				(CL,"Process_update client not found");

	if (g_Dump_Update_Read) Msg("---- UPDATE_Read --- ");

	R_ASSERT(CL->flags.bLocal);
	// while has information
	while (!P.r_eof())
	{
		// find entity
		u16				ID;
		u8				size;

		P.r_u16			(ID);
		P.r_u8			(size);
		u32	_pos		= P.r_tell();
		CSE_Abstract	*E	= ID_to_entity(ID);
		
		if (E) {
			//Msg				("sv_import: %d '%s'",E->ID,E->name_replace());
			E->net_Ready	= TRUE;
			E->UPDATE_Read	(P);

			if (g_Dump_Update_Read) Msg("* %s : %d - %d", E->name(), size, P.r_tell() - _pos);

			if ((P.r_tell()-_pos) != size)	{
				string16	tmp;
				CLSID2TEXT	(E->m_tClassID,tmp);
				Debug.fatal	(DEBUG_INFO,"Beer from the creator of '%s'",tmp);
			}
		}
		else
			P.r_advance	(size);
	}
	if (g_Dump_Update_Read) Msg("-------------------- ");

#endif
}

void xrServer::Process_save(NET_Packet& P, ClientID sender)
{
	xrClientData* CL		= ID_to_client(sender);
	R_ASSERT2				(CL,"Process_save client not found");
	CL->net_Ready			= TRUE;

	R_ASSERT(CL->flags.bLocal);
	// while has information
	while (!P.r_eof())
	{
		// find entity
		u16				ID;
		u16				size;

		P.r_u16			(ID);
		P.r_u16			(size);
		s32				_pos_start	= P.r_tell	();
		CSE_Abstract	*E	= ID_to_entity(ID);

		if (E) {
			E->net_Ready = TRUE;
			E->load		(P);
		}
		else
			P.r_advance	(size);
		s32				_pos_end	= P.r_tell	();
		s32				_size		= size;
		if				(_size != (_pos_end-_pos_start))	{
			Msg			("! load/save mismatch, object: '%s'",E?E->name_replace():"unknown");
			s32			_rollback	= _pos_start+_size;
			P.r_seek	(_rollback);
		}
	}
}
