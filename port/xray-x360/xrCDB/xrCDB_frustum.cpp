#include "stdafx.h"
#pragma hdrstop

#include "xrCDB.h"
#include "xrCDB_tree_walk.h"
#include "frustum.h"

using namespace CDB;
using namespace Opcode;

template <bool bClass3, bool bFirst>
class frustum_collider
{
public:
	COLLIDER*		dest;
	TRI*			tris;
	Fvector*		verts;
	
	const CFrustum*	F;
	
	IC void			_init		(COLLIDER* CL, Fvector* V, TRI* T, const CFrustum* _F)
	{
		dest		= CL;
		tris		= T;
		verts		= V;
		F			= _F;
	}
	IC EFC_Visible	_box		(Fvector& C, Fvector& E, u32& mask)
	{
		Fvector		mM[2];
		mM[0].sub	(C,E);
		mM[1].add	(C,E);
		return F->testAABB		(&mM[0].x,mask);
	}
	void			_prim		(DWORD prim)
	{
		if (bClass3)	{
			sPoly		src,dst;
			src.resize	(3);
			src[0]		= verts[ tris[prim].verts[0] ];
			src[1]		= verts[ tris[prim].verts[1] ];
			src[2]		= verts[ tris[prim].verts[2] ];
			if (F->ClipPoly(src,dst))
			{
				RESULT& R	= dest->r_add();
				R.id		= prim;
				R.verts[0]	= verts[ tris[prim].verts[0] ];
				R.verts[1]	= verts[ tris[prim].verts[1] ];
				R.verts[2]	= verts[ tris[prim].verts[2] ];
				R.dummy		= tris[prim].dummy;
			}
		} else {
			RESULT& R	= dest->r_add();
			R.id		= prim;
			R.verts[0]	= verts[ tris[prim].verts[0] ];
			R.verts[1]	= verts[ tris[prim].verts[1] ];
			R.verts[2]	= verts[ tris[prim].verts[2] ];
			R.dummy		= tris[prim].dummy;
		}
	}
	
	template<class Node>
	void _stab(Node node, u32 mask)
	{
		// Actual frustum/aabb test
		EFC_Visible	result		= _box((Fvector&)cform_bounds(node).mCenter,(Fvector&)cform_bounds(node).mExtents,mask);
		if (fcvNone == result)	return;
		
		// 1st chield
		const CFormChildren<Node> children(node);
		if (children.HasLeaf())	_prim	(children.GetPrimitive());
		else					_stab	(children.GetPos(),mask);
		
		// Early exit for "only first"
		if (bFirst && dest->r_count())												return;
		
		// 2nd chield
		if (children.HasLeaf2())	_prim	(children.GetPrimitive2());
		else					_stab	(children.GetNeg(),mask);
	}
};

void COLLIDER::frustum_query(const MODEL *m_def, const CFrustum& F)
{
	m_def->syncronize		();

	// Get nodes
	const AABBNoLeafTree*	T	= (const AABBNoLeafTree*)m_def->tree->GetTree();
	const DWORD				mask= F.getMask();
	r_clear					();
	
	// Binary dispatcher
	if (frustum_mode&OPT_FULL_TEST) 
	{
		if (frustum_mode&OPT_ONLYFIRST)
		{
			frustum_collider<true,true> BC;
			BC._init	(this,m_def->verts,m_def->tris,&F);
			cform_walk(BC,*T,mask);
		} else {
			frustum_collider<true,false> BC;
			BC._init	(this,m_def->verts,m_def->tris,&F);
			cform_walk(BC,*T,mask);
		}
	} else {
		if (frustum_mode&OPT_ONLYFIRST)
		{
			frustum_collider<false,true> BC;
			BC._init	(this,m_def->verts,m_def->tris,&F);
			cform_walk(BC,*T,mask);
		} else {
			frustum_collider<false,false> BC;
			BC._init	(this,m_def->verts,m_def->tris,&F);
			cform_walk(BC,*T,mask);
		}
	}
}
