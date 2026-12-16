#include "stdafx.h"
#include "ISpatial.h"

extern Fvector	c_spatial_offset[8];

template <bool b_first>
class	walker
{
public:
	u32				mask;
	Fvector			center;
	Fvector			size;
	Fbox			box;
	ISpatial_DB*	space;
public:
	walker					(ISpatial_DB*	_space, u32 _mask, const Fvector& _center, const Fvector&	_size)
	{
		mask	= _mask;
		center	= _center;
		size	= _size;
		box.setb(center,size);
		space	= _space;
	}
	bool test_items(ISpatial_NODE* N)
	{
		// test items
		xr_vector<ISpatial*>::iterator _it	=	N->items.begin	();
		xr_vector<ISpatial*>::iterator _end	=	N->items.end	();
		for (; _it!=_end; _it++)
		{
			ISpatial*		S	= *_it;
			if (0==(S->spatial.type&mask))	continue;

			Fvector&		sC		= S->spatial.sphere.P;
			float			sR		= S->spatial.sphere.R;
			Fbox			sB;		sB.set	(sC.x-sR, sC.y-sR, sC.z-sR, sC.x+sR, sC.y+sR, sC.z+sR);
			if (!sB.intersect(box))	continue;

			space->q_result->push_back	(S);
			if (b_first)			return true;
		}

		return false;
	}
	void		walk		(ISpatial_NODE* N, Fvector& n_C, float n_R)
	{
		// box
		float	n_vR	=		2*n_R;
		Fbox	BB;		BB.set	(n_C.x-n_vR, n_C.y-n_vR, n_C.z-n_vR, n_C.x+n_vR, n_C.y+n_vR, n_C.z+n_vR);
		if		(!BB.intersect(box))			return;

		if (test_items(N)) return;

		// recurse
		float	c_R		= n_R/2;
		for (u32 octant=0; octant<8; octant++)
		{
			if (0==N->children[octant])	continue;
			Fvector		c_C;			c_C.mad	(n_C,c_spatial_offset[octant],c_R);
			walk						(N->children[octant],c_C,c_R);
			if (b_first && !space->q_result->empty())	return;
		}
	}
};

#ifdef _XBOX
#include "physics_box_walk_xbox.h"
#include "rain_box_walk_xbox.h"
#endif

void	ISpatial_DB::q_box			(xr_vector<ISpatial*>& R, u32 _o, u32 _mask, const Fvector& _center, const Fvector& _size)
{
	cs.Enter			();
	q_result			= &R;
	q_result->clear_not_free		();
#ifdef _XBOX
	if (this == g_SpatialSpace && _o == O_ONLYFIRST && _mask == STYPE_COLLIDEABLE)
	{
		walker<true> query(this,_mask,_center,_size);
		walk_rain_box(query);
#ifdef XR_RAIN_BOX_BENCHMARK
		if (rain_box_enabled && rain_box_audit) {
			ISpatial* const found=R.empty() ? NULL : R.front();
			R.clear_not_free();
			query.walk(m_root,m_center,m_bounds);
			++rain_box_stats.audited;
			if (found!=(R.empty() ? NULL : R.front())) ++rain_box_stats.mismatches;
		}
#endif
		cs.Leave();
		return;
	}
	if (this == g_SpatialSpacePhysic && !_o && _mask == STYPE_PHYSIC)
	{
		walker<false> query(this, _mask, _center, _size);
		walk_physics_box(query, &_center);
	}
	else
#endif
	if (_o & O_ONLYFIRST)			{ walker<true>	W(this,_mask,_center,_size);	W.walk(m_root,m_center,m_bounds); } 
	else							{ walker<false>	W(this,_mask,_center,_size);	W.walk(m_root,m_center,m_bounds); } 
	cs.Leave			();
}

void	ISpatial_DB::q_sphere		(xr_vector<ISpatial*>& R, u32 _o, u32 _mask, const Fvector& _center, const float _radius)
{
	Fvector			_size			= {_radius,_radius,_radius};
	q_box							(R,_o,_mask,_center,_size);
}
