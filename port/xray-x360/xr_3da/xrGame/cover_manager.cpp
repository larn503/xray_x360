////////////////////////////////////////////////////////////////////////////
//	Module 		: cover_manager.cpp
//	Created 	: 24.03.2004
//  Modified 	: 24.03.2004
//	Author		: Dmitriy Iassenev
//	Description : Cover manager class
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "level_graph.h"
#include "cover_manager.h"
#include "ai_space.h"
#include "cover_point.h"
#include "object_broker.h"

#define MIN_COVER_VALUE 16

CCoverManager::CCoverManager				()
{
	m_covers				= 0;
}

CCoverManager::~CCoverManager				()
{
	clear					();
	xr_delete				(m_covers);
}

IC	bool CCoverManager::edge_vertex		(u32 index)
{
	CLevelGraph::CVertex	*v = ai().level_graph().vertex(index);
	return					(
		(!ai().level_graph().valid_vertex_id(v->link(0)) && (v->cover(0) < MIN_COVER_VALUE)) ||
		(!ai().level_graph().valid_vertex_id(v->link(1)) && (v->cover(1) < MIN_COVER_VALUE)) ||
		(!ai().level_graph().valid_vertex_id(v->link(2)) && (v->cover(2) < MIN_COVER_VALUE)) ||
		(!ai().level_graph().valid_vertex_id(v->link(3)) && (v->cover(3) < MIN_COVER_VALUE))
	);
}

IC	bool CCoverManager::cover			(CLevelGraph::CVertex *v, u32 index0, u32 index1)
{
	return					(
		ai().level_graph().valid_vertex_id(v->link(index0)) &&
		ai().level_graph().valid_vertex_id(ai().level_graph().vertex(v->link(index0))->link(index1)) &&
		m_temp[ai().level_graph().vertex(v->link(index0))->link(index1)]
	);
}

IC	bool CCoverManager::critical_point	(CLevelGraph::CVertex *v, u32 index, u32 index0, u32 index1)
{
	return					(
		!ai().level_graph().valid_vertex_id(v->link(index)) &&
		(
			!ai().level_graph().valid_vertex_id(v->link(index0)) || 
			!ai().level_graph().valid_vertex_id(v->link(index1)) ||
			cover(v,index0,index) || 
			cover(v,index1,index)
		)
	);
}

IC	bool CCoverManager::critical_cover	(u32 index)
{
	CLevelGraph::CVertex	*v = ai().level_graph().vertex(index);
	return					(
		critical_point(v,0,1,3) || 
		critical_point(v,2,1,3) || 
		critical_point(v,1,0,2) || 
		critical_point(v,3,0,2)
	);
}

#ifdef _XBOX
namespace {
class CoverTreeLayout : public CCoverManager::CPointQuadTree {
public:
	CoverTreeLayout(const Fbox &box, float cell_size) :
		CCoverManager::CPointQuadTree(box, cell_size, 1, 1) {}

	u32 node_capacity(const CLevelGraph &graph, const xr_vector<u32> &vertices) const
	{
		if (vertices.empty() || m_max_depth == 0)
			return 1;
		if (m_max_depth > 33)
			return 4 * 65536; // Keep the original capacity if the path cannot fit a u64.

		xr_vector<u64> paths;
		paths.reserve(vertices.size());
		for (u32 i = 0; i < vertices.size(); ++i) {
			const Fvector position = graph.vertex_position(graph.vertex(vertices[i]));
			Fvector center = m_center;
			float distance = m_radius;
			u64 path = 0;
			// The last branch leads to a list item, not another quad node.
			for (int depth = 1; depth < m_max_depth; ++depth) {
				distance *= .5f;
				path = (path << 2) | neighbour_index(position, center, distance);
			}
			paths.push_back(path);
		}

		std::sort(paths.begin(), paths.end());
		u32 nodes = m_max_depth;
		for (u32 i = 1; i < paths.size(); ++i) {
			// Sorted paths share every prefix above their highest differing quadrant.
			for (u64 diff = paths[i] ^ paths[i-1]; diff; diff >>= 2)
				++nodes;
		}
		return nodes;
	}
};
}
#endif

void CCoverManager::compute_static_cover	()
{
	clear					();
	xr_delete				(m_covers);
#ifndef _XBOX
	m_covers				= xr_new<CPointQuadTree>(ai().level_graph().header().box(),ai().level_graph().header().cell_size()*.5f,4*65536,2*65536);
#endif
	m_temp.resize			(ai().level_graph().header().vertex_count());

	for (u32 i=0, n = ai().level_graph().header().vertex_count(); i<n; ++i)
		if (ai().level_graph().vertex(i)->cover(0) + ai().level_graph().vertex(i)->cover(1) + ai().level_graph().vertex(i)->cover(2) + ai().level_graph().vertex(i)->cover(3))
			m_temp[i]		= edge_vertex(i);
		else
			m_temp[i]		= false;

#ifdef _XBOX
	CLevelGraph &graph = ai().level_graph();
	xr_vector<u32> vertices;
	for (u32 id = 0; id < graph.header().vertex_count(); ++id)
		if (m_temp[id] && critical_cover(id))
			vertices.push_back(id);
	xr_vector<bool>().swap(m_temp);

	const Fbox &box = graph.header().box();
	const float cell_size = graph.header().cell_size() * .5f;
	u32 nodes = CoverTreeLayout(box, cell_size).node_capacity(graph, vertices);
	u32 items = vertices.empty() ? 1 : vertices.size();
	m_covers = xr_new<CPointQuadTree>(box, cell_size, nodes, items);
	for (u32 i = 0; i < vertices.size(); ++i) {
		const u32 id = vertices[i];
		m_covers->insert(xr_new<CCoverPoint>(graph.vertex_position(graph.vertex(id)), id));
	}
	Msg("* XBOX_COVER_STORAGE points=%u nodes=%u pool_bytes=%u", m_covers->size(), nodes,
		nodes * sizeof(CPointQuadTree::CQuadNode) + items * sizeof(CPointQuadTree::CListItem));
#else
	for (u32 i=0; i<n; ++i)
		if (m_temp[i] && critical_cover(i))
			m_covers->insert(xr_new<CCoverPoint>(ai().level_graph().vertex_position(ai().level_graph().vertex(i)),i));
#endif
}

void CCoverManager::clear					()
{
	if (!get_covers())
		return;

	covers().all			(m_nearest);
	delete_data				(m_nearest);
	m_covers->clear			();
}
