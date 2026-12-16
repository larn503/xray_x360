////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path_storage.cpp
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol path storage
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "patrol_reader_xbox.h"
#endif
#include "patrol_path_storage.h"
#include "patrol_path.h"
#include "patrol_point.h"
#include "levelgamedef.h"

CPatrolPathStorage::~CPatrolPathStorage		()
{
	delete_data					(m_registry);
}

void CPatrolPathStorage::load_raw			(const CLevelGraph *level_graph, const CGameLevelCrossTable *cross, const CGameGraph *game_graph, IReader &stream)
{
#ifdef _XBOX
    XrPatrol::Counts counts;LPCSTR error="unset";
    R_ASSERT2(XrPatrol::validate(stream,counts,error),error);
    IReader* chunk=stream.open_chunk(WAY_PATROLPATH_CHUNK);
    if(!chunk)return;
    u32 iterator;
    for(IReader* child=chunk->open_chunk_iterator(iterator);child;child=chunk->open_chunk_iterator(iterator,child)) {
        XrPatrol::PathView view;
        R_ASSERT2(XrPatrol::validate_path(child->pointer(),u32(child->length()),view,error),error);
        shared_str name=(LPCSTR)view.name;
        R_ASSERT2(m_registry.find(name)==m_registry.end(),"Duplicated patrol path registry entry");
        CPatrolPath* path=xr_new<CPatrolPath>(name);
        path->load_raw(level_graph,cross,game_graph,*child);
        m_registry.insert(std::make_pair(name,path));
    }
    chunk->close();
#else
	IReader						*chunk = stream.open_chunk(WAY_PATROLPATH_CHUNK);

	if (!chunk)
		return;
		
	u32							chunk_iterator;
	for (IReader *sub_chunk = chunk->open_chunk_iterator(chunk_iterator); sub_chunk; sub_chunk = chunk->open_chunk_iterator(chunk_iterator,sub_chunk)) {
		R_ASSERT				(sub_chunk->find_chunk(WAYOBJECT_CHUNK_VERSION));
		R_ASSERT				(sub_chunk->r_u16() == WAYOBJECT_VERSION);
		R_ASSERT				(sub_chunk->find_chunk(WAYOBJECT_CHUNK_NAME));

		shared_str				patrol_name;
		sub_chunk->r_stringZ	(patrol_name);
		const_iterator			I = m_registry.find(patrol_name);
		VERIFY3					(I == m_registry.end(),"Duplicated patrol path found",*patrol_name);
		m_registry.insert		(
			std::make_pair(
				patrol_name,
				&xr_new<CPatrolPath>(
					patrol_name
				)->load_raw(
					level_graph,
					cross,
					game_graph,
					*sub_chunk
				)
			)
		);
	}
	
	chunk->close				();
#endif
}

#ifdef _XBOX
namespace {
u32 patrol_count(IReader& parent){
    IReader* count=parent.open_chunk(0);
    R_ASSERT2(count && count->elapsed()==4,"Invalid serialized patrol count");
    const u32 size=XrPatrol::word(static_cast<const u8*>(count->pointer()));
    count->close();
    return size;
}

void load_spawn_patrol(CPatrolPath& path,IReader& graph){
    const u32 count=patrol_count(graph);
    IReader* vertices=graph.open_chunk(1);
    R_ASSERT2(vertices,"Missing serialized patrol vertices");
    u32 order,loaded=0;
    for(IReader* v=vertices->open_chunk_iterator(order);v;v=vertices->open_chunk_iterator(order,v)){
        const u32 id=patrol_count(*v);
        R_ASSERT2(!path.vertex(id),"Duplicate patrol point");
        IReader* record=v->open_chunk(1);
        R_ASSERT2(record,"Missing serialized patrol point");
        CPatrolPoint point(&path);
        point.load(*record);
        path.add_vertex(point,id);
        record->close();
        ++loaded;
    }
    vertices->close();
    R_ASSERT2(loaded==count,"Incorrect patrol point count");
    IReader* edges=graph.open_chunk(2);
    while(edges && !edges->eof()){
        R_ASSERT2(edges->elapsed()>=8,"Truncated patrol edge group");
        const u8* p=static_cast<const u8*>(edges->pointer());
        const u32 from=XrPatrol::word(p), links=XrPatrol::word(p+4);
        edges->advance(8);
        R_ASSERT2(path.vertex(from) && links && links<=u32(edges->elapsed())/8,"Invalid patrol edge group");
        for(u32 k=0;k<links;++k){
            p=static_cast<const u8*>(edges->pointer());
            const u32 to=XrPatrol::word(p);
            const float weight=XrPatrol::real(p+4);
            R_ASSERT2(path.vertex(to) && _valid(weight),"Invalid patrol edge");
            path.add_edge(from,to,weight);
            edges->advance(8);
        }
    }
    if(edges)edges->close();
}
}
#endif
void CPatrolPathStorage::load				(IReader &stream)
{
#ifdef _XBOX
    const u32 expected=patrol_count(stream);
    IReader* paths=stream.open_chunk(1);
    R_ASSERT2(paths,"Missing serialized patrol paths");
    delete_data(m_registry);
    u32 order,count=0;
    for(IReader* entry=paths->open_chunk_iterator(order);entry;entry=paths->open_chunk_iterator(order,entry)){
        IReader* key=entry->open_chunk(0);
        R_ASSERT2(key && key->elapsed()>0,"Missing serialized patrol name");
        const char* name=static_cast<const char*>(key->pointer());
        R_ASSERT2(memchr(name,0,key->elapsed())==name+key->elapsed()-1,"Invalid serialized patrol name");
        shared_str registered=name;
        key->close();
        R_ASSERT2(m_registry.find(registered)==m_registry.end(),"Duplicate serialized patrol path");
        IReader* graph=entry->open_chunk(1);
        R_ASSERT2(graph,"Missing serialized patrol graph");
        CPatrolPath* path=xr_new<CPatrolPath>(registered);
        load_spawn_patrol(*path,*graph);
        graph->close();
        m_registry.insert(std::make_pair(registered,path));
        ++count;
    }
    paths->close();
    R_ASSERT2(count==expected,"Serialized patrol path count mismatch");
    Msg("SPAWN_IMPORT patrol_paths=%u",count);
#else
	IReader						*chunk;

	chunk						= stream.open_chunk(0);
	u32							size = chunk->r_u32();
	chunk->close				();

	m_registry.clear			();

	PATROL_REGISTRY::value_type	pair;

	chunk						= stream.open_chunk(1);
	for (u32 i=0; i<size; ++i) {
		IReader					*chunk1;
		chunk1					= chunk->open_chunk(i);

		IReader					*chunk2;
		chunk2					= chunk1->open_chunk(0);
        load_data				(pair.first,*chunk2);
		chunk2->close			();

		chunk2					= chunk1->open_chunk(1);
        load_data				(pair.second,*chunk2);
		chunk2->close			();

		chunk1->close			();

		const_iterator			I = m_registry.find(pair.first);
		VERIFY3					(I == m_registry.end(),"Duplicated patrol path found ",*pair.first);
		
#ifdef DEBUG
		pair.second->name		(pair.first);
#endif

		m_registry.insert		(pair);
	}

	chunk->close				();
#endif
}

void CPatrolPathStorage::save				(IWriter &stream)
{
	stream.open_chunk			(0);
	stream.w_u32				(m_registry.size());
	stream.close_chunk			();

	stream.open_chunk			(1);

	PATROL_REGISTRY::iterator	I = m_registry.begin();
	PATROL_REGISTRY::iterator	E = m_registry.end();
	for (int i=0; I != E; ++I, ++i) {
		stream.open_chunk		(i);

		stream.open_chunk		(0);
        save_data				((*I).first,stream);
		stream.close_chunk		();

		stream.open_chunk		(1);
        save_data				((*I).second,stream);
		stream.close_chunk		();

		stream.close_chunk		();
	}

	stream.close_chunk			();
}
