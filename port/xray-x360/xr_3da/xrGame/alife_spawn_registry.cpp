////////////////////////////////////////////////////////////////////////////
//	Module 		: alife_spawn_registry.cpp
//	Created 	: 15.01.2003
//  Modified 	: 12.05.2004
//	Author		: Dmitriy Iassenev
//	Description : ALife spawn registry
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "../../xbox360/runtime/simulation/alife_save_chunk_xbox.h"
#include "../../xrCore/xr_le_reader.h"
#endif
#include "alife_spawn_registry.h"
#include "object_broker.h"
#include "game_base.h"
#include "ai_space.h"
#include "game_graph.h"

#pragma warning(push)
#pragma warning(disable:4995)
#include <malloc.h>
#pragma warning(pop)

CALifeSpawnRegistry::CALifeSpawnRegistry	(LPCSTR section)
{
	m_spawn_name				= "";
	seed						(u32(CPU::QPC() & 0xffffffff));

#ifdef PRIQUEL
	m_game_graph				= 0;
	m_chunk						= 0;
	m_file						= 0;
#endif // PRIQUEL
}

CALifeSpawnRegistry::~CALifeSpawnRegistry	()
{
#ifdef PRIQUEL
	xr_delete					(m_game_graph);
	m_chunk->close				();
	FS.r_close					(m_file);
#endif // PRIQUEL
}

void CALifeSpawnRegistry::save				(IWriter &memory_stream)
{
	Msg							("* Saving spawns...");
#ifdef _XBOX
	const u32 spawnPayload = XrALifeSaveChunk::begin(memory_stream, SPAWN_CHUNK_DATA);
#else
	memory_stream.open_chunk	(SPAWN_CHUNK_DATA);
#endif
	
#ifdef _XBOX
	const u32 identityPayload = XrALifeSaveChunk::begin(memory_stream, 0);
#else
	memory_stream.open_chunk	(0);
#endif
	memory_stream.w_stringZ		(m_spawn_name);
	memory_stream.w				(&header().guid(),sizeof(header().guid()));
#ifdef _XBOX
	XrALifeSaveChunk::finish(memory_stream, identityPayload);
#else
	memory_stream.close_chunk	();
#endif
	
#ifdef _XBOX
	const u32 updatesPayload = XrALifeSaveChunk::begin(memory_stream, 1);
#else
	memory_stream.open_chunk	(1);
#endif
	save_updates				(memory_stream);
#ifdef _XBOX
	XrALifeSaveChunk::finish(memory_stream, updatesPayload);
#else
	memory_stream.close_chunk	();
#endif

#ifdef _XBOX
	XrALifeSaveChunk::finish(memory_stream, spawnPayload);
#else
	memory_stream.close_chunk	();
#endif
}

void CALifeSpawnRegistry::load				(IReader &file_stream, LPCSTR game_name)
{
	R_ASSERT					(FS.exist(game_name));

	IReader						*chunk, *chunk0;
	Msg							("* Loading spawn registry...");
	R_ASSERT2					(file_stream.find_chunk(SPAWN_CHUNK_DATA),"Cannot find chunk SPAWN_CHUNK_DATA!");
	chunk0						= file_stream.open_chunk(SPAWN_CHUNK_DATA);
	
	xrGUID						guid;
	chunk						= chunk0->open_chunk(0);
	VERIFY						(chunk);
	chunk->r_stringZ			(m_spawn_name);
	chunk->r					(&guid,sizeof(guid));
	chunk->close				();

	string_path					file_name;
	bool						file_exists = !!FS.exist(file_name, "$game_spawn$", *m_spawn_name, ".spawn");
	R_ASSERT3					(file_exists,"Can't find spawn file:",*m_spawn_name);
	
#ifndef PRIQUEL
	IReader						*m_file = 0;
#endif // PRIQUEL
	VERIFY						(!m_file);
	m_file						= FS.r_open(file_name);
	load						(*m_file,&guid);
#ifndef PRIQUEL
	FS.r_close					(m_file);
#endif // PRIQUEL

	chunk0->close				();
}

void CALifeSpawnRegistry::load				(LPCSTR spawn_name)
{
	Msg							("* Loading spawn registry...");
	m_spawn_name				= spawn_name;
	string_path					file_name;
	R_ASSERT3					(FS.exist(file_name, "$game_spawn$", *m_spawn_name, ".spawn"),"Can't find spawn file:",*m_spawn_name);
	
#ifndef PRIQUEL
	IReader						*m_file = 0;
#endif // PRIQUEL
	VERIFY						(!m_file);
	m_file						= FS.r_open(file_name);
	load						(*m_file);
#ifndef PRIQUEL
	FS.r_close					(m_file);
#endif // PRIQUEL
}

struct dummy {
    int count;
    lua_State* state;
    int ref;
};

//#include "pch_script.h"

void CALifeSpawnRegistry::load				(IReader &file_stream, xrGUID *save_guid)
{
	IReader						*chunk;
	chunk						= file_stream.open_chunk(0);
#ifdef _XBOX
    R_ASSERT2(chunk,"Missing all.spawn header");
#endif
	m_header.load				(*chunk);
	chunk->close				();
	R_ASSERT2					(!save_guid || (*save_guid == header().guid()),"Saved game doesn't correspond to the spawn : DELETE SAVED GAME!");

	chunk						= file_stream.open_chunk(1);
#ifdef _XBOX
    R_ASSERT2(chunk,"Missing spawn graph");
    IReader* sizeChunk=chunk->open_chunk(0);
    R_ASSERT2(sizeChunk && sizeChunk->elapsed()==4 && xr_read_le32(static_cast<const u8*>(sizeChunk->pointer()))==header().count(),"Spawn graph count mismatch");
    sizeChunk->close();
    IReader* list=chunk->open_chunk(1);
    R_ASSERT2(list && header().count()<65536,"Invalid spawn vertices");
    m_spawns.clear();
    u32 ordinal=0,loaded=0;
    for(IReader* vertex=list->open_chunk_iterator(ordinal);vertex;vertex=list->open_chunk_iterator(ordinal,vertex)){
        IReader* key=vertex->open_chunk(0);
        R_ASSERT2(key && key->elapsed()==2,"Missing spawn vertex id");
        const u16 id=xr_read_le16(static_cast<const u8*>(key->pointer()));
        key->close();
        R_ASSERT2(m_spawns.vertices().find(id)==m_spawns.vertices().end(),"Duplicate spawn vertex");
        IReader* payload=vertex->open_chunk(1);
        R_ASSERT2(payload,"Missing spawn vertex entity");
        CServerEntityWrapper* object=xr_new<CServerEntityWrapper>();
        object->load(*payload);
        payload->close();
        m_spawns.add_vertex(object,id);
        ++loaded;
    }
    list->close();
    R_ASSERT2(loaded==header().count(),"Spawn vertex count mismatch");
    IReader* edges=chunk->open_chunk(2);
    while(edges && !edges->eof()){
        R_ASSERT2(edges->elapsed()>=6,"Incomplete spawn edge group");
        const u8* data=static_cast<const u8*>(edges->pointer());
        const u16 from=xr_read_le16(data);
        const u32 count=xr_read_le32(data+2);
        edges->advance(6);
        R_ASSERT2(m_spawns.vertex(from) && count && count<=u32(edges->elapsed())/6,"Invalid spawn edge group");
        for(u32 i=0;i<count;++i){
            data=static_cast<const u8*>(edges->pointer());
            const u16 to=xr_read_le16(data);
            const u32 raw=xr_read_le32(data+2);
            float weight;CopyMemory(&weight,&raw,sizeof(weight));
            R_ASSERT2(m_spawns.vertex(to) && _valid(weight),"Invalid spawn edge");
            m_spawns.add_edge(from,to,weight);
            edges->advance(6);
        }
    }
    if(edges)edges->close();
    Msg("SPAWN_IMPORT vertices=%u",loaded);
#else
	m_spawns.load				(*chunk);
#endif
	chunk->close				();

#if 0
	SPAWN_GRAPH::vertex_iterator			I = m_spawns.vertices().begin();
	SPAWN_GRAPH::vertex_iterator			E = m_spawns.vertices().end();
	for ( ; I != E; ++I) {
		luabind::wrap_base		*base = smart_cast<luabind::wrap_base*>(&(*I).second->data()->object());
		if (!base)
			continue;

		if (xr_strcmp((*I).second->data()->object().name_replace(),"rostok_stalker_outfit"))
			continue;

		dummy					*_dummy = (dummy*)((void*)base->m_self.m_impl);
		lua_State				**_state = &_dummy->state;
		Msg						("0x%08x",*(int*)&_state);
		break;
	}
#endif

	chunk						= file_stream.open_chunk(2);
#ifdef _XBOX
    R_ASSERT2(chunk && chunk->elapsed()>=4,"Missing artefact spawn positions");
    const u32 positions=xr_read_le32(static_cast<const u8*>(chunk->pointer()));
    chunk->advance(4);
    C_ASSERT(sizeof(CGameGraph::CLevelPoint)==20);
    R_ASSERT2(u64(positions)*20==u32(chunk->elapsed()),"Invalid artefact spawn extent");
    m_artefact_spawn_positions.resize(positions);
    for(u32 i=0;i<positions;++i){
        // The on-disk fields are x,y,z, node and distance, each one 32-bit word.
        u32 words[5];
        for(u32 k=0;k<5;++k)words[k]=xr_read_le32(static_cast<const u8*>(chunk->pointer())+k*4);
        CopyMemory(&m_artefact_spawn_positions[i],words,20);
        chunk->advance(20);
    }
    Msg("SPAWN_IMPORT artefact_positions=%u",positions);
#else
	load_data					(m_artefact_spawn_positions,*chunk);
#endif
	chunk->close				();

	chunk						= file_stream.open_chunk(3);
	R_ASSERT2					(chunk,"Spawn version mismatch - REBUILD SPAWN!");
	ai().patrol_path_storage	(*chunk);
	chunk->close				();

#ifdef PRIQUEL
	VERIFY						(!m_chunk);
	m_chunk						= file_stream.open_chunk(4);
	R_ASSERT2					(m_chunk,"Spawn version mismatch - REBUILD SPAWN!");

	VERIFY						(!m_game_graph);
	m_game_graph				= xr_new<CGameGraph>(*m_chunk);
	ai().game_graph				(m_game_graph);
#endif // PRIQUEL

	R_ASSERT2					(header().graph_guid() == ai().game_graph().header().guid(),"Spawn doesn't correspond to the graph : REBUILD SPAWN!");

	build_story_spawns			();

	build_root_spawns			();

	Msg							("* %d spawn points are successfully loaded",m_spawns.vertex_count());
}

void CALifeSpawnRegistry::save_updates		(IWriter &stream)
{
	SPAWN_GRAPH::vertex_iterator			I = m_spawns.vertices().begin();
	SPAWN_GRAPH::vertex_iterator			E = m_spawns.vertices().end();
	for ( ; I != E; ++I) {
#ifdef _XBOX
		const u32 vertexPayload = XrALifeSaveChunk::begin(stream, (*I).second->vertex_id());
#else
		stream.open_chunk					((*I).second->vertex_id());
#endif
		(*I).second->data()->save_update	(stream);
#ifdef _XBOX
		XrALifeSaveChunk::finish(stream, vertexPayload);
#else
		stream.close_chunk					();
#endif
	}
}

void CALifeSpawnRegistry::load_updates		(IReader &stream)
{
	u32								vertex_id;
	for (IReader *chunk = stream.open_chunk_iterator(vertex_id); chunk; chunk = stream.open_chunk_iterator(vertex_id,chunk)) {
		VERIFY						(u32(ALife::_SPAWN_ID(-1)) > vertex_id);
		const SPAWN_GRAPH::CVertex	*vertex = m_spawns.vertex(ALife::_SPAWN_ID(vertex_id));
		VERIFY						(vertex);
		vertex->data()->load_update	(*chunk);
	}
}

void CALifeSpawnRegistry::build_root_spawns	()
{
	m_temp0.clear		();
	m_temp1.clear		();

	{
		SPAWN_GRAPH::const_vertex_iterator	I = m_spawns.vertices().begin();
		SPAWN_GRAPH::const_vertex_iterator	E = m_spawns.vertices().end();
		for ( ; I != E; ++I)
			m_temp0.push_back				((*I).second->vertex_id());
	}

	{
		SPAWN_GRAPH::const_vertex_iterator	I = m_spawns.vertices().begin();
		SPAWN_GRAPH::const_vertex_iterator	E = m_spawns.vertices().end();
		for ( ; I != E; ++I) {
			SPAWN_GRAPH::const_iterator	i = (*I).second->edges().begin();
			SPAWN_GRAPH::const_iterator	e = (*I).second->edges().end();
			for ( ; i != e; ++i)
				m_temp1.push_back			((*i).vertex_id());
		}
	}

	process_spawns							(m_temp0);
	process_spawns							(m_temp1);
	
	m_spawn_roots.resize					(m_temp0.size() + m_temp1.size());
	xr_vector<ALife::_SPAWN_ID>::iterator	I = std::set_difference(
		m_temp0.begin(),
		m_temp0.end(),
		m_temp1.begin(),
		m_temp1.end(),
		m_spawn_roots.begin()
	);

	m_spawn_roots.erase						(I,m_spawn_roots.end());
}

void CALifeSpawnRegistry::build_story_spawns()
{
	SPAWN_GRAPH::const_vertex_iterator	I = m_spawns.vertices().begin();
	SPAWN_GRAPH::const_vertex_iterator	E = m_spawns.vertices().end();
	for ( ; I != E; ++I) {
		CSE_ALifeObject					*object = smart_cast<CSE_ALifeObject*>(&(*I).second->data()->object());
		VERIFY							(object);
		if (object->m_spawn_story_id == INVALID_SPAWN_STORY_ID)
			continue;

		m_spawn_story_ids.insert		(std::make_pair(object->m_spawn_story_id,(*I).first));
	}
}
