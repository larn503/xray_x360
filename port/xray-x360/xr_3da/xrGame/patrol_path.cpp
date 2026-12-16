////////////////////////////////////////////////////////////////////////////
//	Module 		: patrol_path.cpp
//	Created 	: 15.06.2004
//  Modified 	: 15.06.2004
//	Author		: Dmitriy Iassenev
//	Description : Patrol path
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "patrol_reader_xbox.h"
#endif
#include "patrol_path.h"
#include "levelgamedef.h"

LPCSTR TEST_PATROL_PATH_NAME		= "val_dogs_nest4_centre";

CPatrolPath::CPatrolPath			(shared_str name)
{
#ifdef DEBUG
	m_name			= name;
#endif
}

CPatrolPath	&CPatrolPath::load_raw	(const CLevelGraph *level_graph, const CGameLevelCrossTable *cross, const CGameGraph *game_graph, IReader &stream)
{
#ifdef _XBOX
    R_ASSERT2(stream.tell()==0&&stream.length()>=0,"Patrol path reader position");
    R_ASSERT2(empty(),"Patrol path reload is not supported");
    XrPatrol::PathView view;LPCSTR error="unset";
    R_ASSERT2(XrPatrol::validate_path(stream.pointer(),u32(stream.length()),view,error),error);
    IReader points((void*)view.points,view.point_bytes);points.advance(2);
    for(u32 i=0;i<view.point_count;++i)
        add_vertex(CPatrolPoint(this).load_raw(level_graph,cross,game_graph,points),i);
    for(u32 i=0;i<view.edge_count;++i) {
        const u8* edge=view.links+2+8*i;
        add_edge(XrPatrol::half(edge),XrPatrol::half(edge+2),XrPatrol::real(edge+4));
    }
    return *this;
#else
	R_ASSERT		(stream.find_chunk(WAYOBJECT_CHUNK_POINTS));
	u32				vertex_count = stream.r_u16();
	for (u32 i=0; i<vertex_count; ++i)
		add_vertex	(CPatrolPoint(this).load_raw(level_graph,cross,game_graph,stream),i);

	R_ASSERT		(stream.find_chunk(WAYOBJECT_CHUNK_LINKS));
	u32				edge_count = stream.r_u16();
	for (u32 i=0; i < edge_count; ++i) {
		u16			vertex0 = stream.r_u16();
		u16			vertex1 = stream.r_u16();
		float		probability = stream.r_float();
		add_edge	(vertex0,vertex1,probability);
	}

	return			(*this);
#endif
}

CPatrolPath::~CPatrolPath	()
{
}

#ifdef DEBUG
void CPatrolPath::load		(IReader &stream)
{
	inherited::load	(stream);
	vertex_iterator	I = vertices().begin();
	vertex_iterator	E = vertices().end();
	for ( ; I != E; ++I)
		(*I).second->data().path	(this);
}
#endif
