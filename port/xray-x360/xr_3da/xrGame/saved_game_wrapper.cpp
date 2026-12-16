////////////////////////////////////////////////////////////////////////////
//	Module 		: saved_game_wrapper.cpp
//	Created 	: 21.02.2006
//  Modified 	: 21.02.2006
//	Author		: Dmitriy Iassenev
//	Description : saved game wrapper class
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "saved_game_wrapper.h"
#include "alife_time_manager.h"
#include "alife_object_registry.h"
#include "xrServer_Objects_ALife_Monsters.h"
#include "ai_space.h"
#include "game_graph.h"
#include "alife_simulator_header.h"
#ifdef _XBOX
#include "alife_transition_save_xbox.h"
#include "clsid_game.h"
#include "xrMessages.h"
#include "../../xrNetServer/NET_SpawnEnvelope.h"
#include "../../xrNetServer/NET_utils.h"

namespace {
GameGraph::_GRAPH_ID preview_graph_id(IReader& records, u32 count,
    const CSE_ALifeCreatureActor& actor, const CGameGraph& game_graph)
{
    XboxTransitionDestination destination(actor, game_graph);
    for (u32 index = 1; index < count && destination.needs_match(); ++index) {
        const int start = records.tell();
        if (records.elapsed() < int(sizeof(u16)))
            return actor.m_tGraphID;
        const u16 spawn_size = records.r_u16();
        if (spawn_size <= sizeof(u16) || spawn_size > NET_PacketSizeLimit ||
            records.elapsed() < int(spawn_size + sizeof(u16)))
            return actor.m_tGraphID;
        u8* const spawn = static_cast<u8*>(records.pointer());
        records.advance(spawn_size);
        const u16 update_size = records.r_u16();
        if (update_size < sizeof(u16) || update_size > NET_PacketSizeLimit ||
            records.elapsed() < int(update_size))
            return actor.m_tGraphID;
        const u8* update = static_cast<const u8*>(records.pointer());
        records.advance(update_size);

        const LPCSTR section = reinterpret_cast<LPCSTR>(spawn + sizeof(u16));
        if (!memchr(section, 0, spawn_size - sizeof(u16)) ||
            !pSettings->line_exist(section, "class") ||
            pSettings->r_clsid(section, "class") != CLSID_LEVEL_CHANGER)
            continue;

        xr_spawn::envelope envelope;
        LPCSTR reason = 0;
        if (!xr_spawn::validate118(spawn, spawn_size, envelope, reason) ||
            xr_spawn::le16(update) != M_UPDATE)
            return actor.m_tGraphID;
        IReader entry(spawn - sizeof(u16), records.tell() - start);
        CSE_ALifeDynamicObject* object = CALifeObjectRegistry::get_object(entry);
        const CSE_ALifeLevelChanger* changer = smart_cast<CSE_ALifeLevelChanger*>(object);
        if (changer)
            destination.observe(*changer);
        F_entity_Destroy(object);
    }
    return destination.graph_id();
}
}
#endif

extern LPCSTR alife_section;

LPCSTR CSavedGameWrapper::saved_game_full_name	(LPCSTR saved_game_name, string_path& result)
{
	string_path					temp;
	strconcat					(sizeof(temp),temp,saved_game_name,SAVE_EXTENSION);
	FS.update_path				(result,"$game_saves$",temp);
	return						(result);
}

bool CSavedGameWrapper::saved_game_exist		(LPCSTR saved_game_name)
{
	string_path					file_name;
	return						(!!FS.exist(saved_game_full_name(saved_game_name,file_name)));
}

bool CSavedGameWrapper::valid_saved_game		(IReader &stream)
{
	if (stream.length() < 8)
		return					(false);

	if (stream.r_u32() != u32(-1))
		return					(false);

	if (stream.r_u32() < 0x0002)
		return					(false);

	return						(true);
}

bool CSavedGameWrapper::valid_saved_game		(LPCSTR saved_game_name)
{
	string_path					file_name;
	if (!FS.exist(saved_game_full_name(saved_game_name,file_name)))
		return					(false);

	IReader						*stream = FS.r_open(file_name);
#ifdef _XBOX
	if (!stream)
		return false;
#endif
	bool						result = valid_saved_game(*stream);
	FS.r_close					(stream);
	return						(result);
}

CSavedGameWrapper::CSavedGameWrapper		(LPCSTR saved_game_name)
{
	string_path					file_name;
	saved_game_full_name		(saved_game_name,file_name);
	R_ASSERT3					(FS.exist(file_name),"There is no saved game ",file_name);
	
	IReader						*stream = FS.r_open(file_name);
#ifdef _XBOX
	if (!stream || !valid_saved_game(*stream)) {
		if (stream)
			FS.r_close(stream);
#else
	if (!valid_saved_game(*stream)) {
		FS.r_close				(stream);
#endif
		CALifeTimeManager		time_manager(alife_section);
		m_game_time				= time_manager.game_time();
		m_actor_health			= 1.f;
		m_level_id				= ai().game_graph().header().levels().begin()->first;
		return;
	}

	u32							source_count = stream->r_u32();
	void						*source_data = xr_malloc(source_count);
	rtc_decompress				(source_data,source_count,stream->pointer(),stream->length() - 3*sizeof(u32));
	FS.r_close					(stream);

	IReader						reader(source_data,source_count);

	{
		CALifeTimeManager		time_manager(alife_section);
		time_manager.load		(reader);
		m_game_time				= time_manager.game_time();
	}

	{
#ifdef _XBOX
		const u32 bytes = reader.find_chunk(OBJECT_CHUNK_DATA);
		R_ASSERT2(bytes >= sizeof(u32), "Can't find chunk OBJECT_CHUNK_DATA!");
		IReader records(reader.pointer(), bytes);
		const u32 count = records.r_u32();
		R_ASSERT(count > 0);
		CSE_ALifeDynamicObject* object = CALifeObjectRegistry::get_object(records);
#else
		R_ASSERT2				(reader.find_chunk(OBJECT_CHUNK_DATA),"Can't find chunk OBJECT_CHUNK_DATA!");
		u32						count = reader.r_u32();
		VERIFY					(count > 0);
		CSE_ALifeDynamicObject	*object = CALifeObjectRegistry::get_object(reader);
#endif
		VERIFY					(object->ID == 0);
		CSE_ALifeCreatureActor	*actor = smart_cast<CSE_ALifeCreatureActor*>(object);
		VERIFY					(actor);

		m_actor_health			= actor->g_Health();
#ifdef _XBOX
		const CGameGraph& game_graph = ai().game_graph();
		const GameGraph::_GRAPH_ID graph_id = preview_graph_id(records, count, *actor, game_graph);
		m_level_id = game_graph.valid_vertex_id(graph_id)
			? game_graph.vertex(graph_id)->level_id() : GameGraph::_LEVEL_ID(-1);
		if (graph_id != actor->m_tGraphID)
			Msg("ALIFE_TRANSITION menu destination graph=%u corrected=%u node=%u",
				unsigned(actor->m_tGraphID), unsigned(graph_id), actor->m_tNodeID);
#else
		m_level_id				= ai().game_graph().vertex(object->m_tGraphID)->level_id();
#endif

		F_entity_Destroy		(object);
	}

	xr_free						(source_data);
}
