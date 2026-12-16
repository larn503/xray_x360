#include "stdafx.h"
#pragma hdrstop
#ifndef _XBOX
#pragma warning(push)
#pragma warning(disable:4995)
#include <xmmintrin.h>
#pragma warning(pop)
#endif

#include "xrCDB.h"
#include "xrCDB_tree_walk.h"
#ifdef _XBOX
#include "rain_ray_options_xbox.h"
#endif

using namespace		CDB;
using namespace		Opcode;

// can you say "barebone"?
#ifndef _MM_ALIGN16
#	define _MM_ALIGN16	__declspec(align(16))
#endif // _MM_ALIGN16

struct	_MM_ALIGN16		vec_t	: public Fvector3	{ 
	float		pad; 
};
vec_t	vec_c	( float _x, float _y, float _z)	{ vec_t v; v.x=_x;v.y=_y;v.z=_z;v.pad=0; return v; }
#ifndef _XBOX
struct _MM_ALIGN16		aabb_t	{ 
	vec_t		min;
	vec_t		max;
};
#endif
struct _MM_ALIGN16		ray_t	{
	vec_t		pos;
	vec_t		inv_dir;
	vec_t		fwd_dir;
};
struct ray_segment_t {
	float		t_near,t_far;
};

ICF u32&	uf			(float &x)	{ return (u32&)x; }
ICF BOOL	isect_fpu	(const Fvector& min, const Fvector& max, const ray_t &ray, Fvector& coord)
{
	Fvector				MaxT;
	MaxT.x=MaxT.y=MaxT.z=-1.0f;
	BOOL Inside			= TRUE;

	// Find candidate planes.
	if(ray.pos[0] < min[0]) {
		coord[0]	= min[0];
		Inside		= FALSE;
		if(uf(ray.inv_dir[0]))	MaxT[0] = (min[0] - ray.pos[0]) * ray.inv_dir[0]; // Calculate T distances to candidate planes
	} else if(ray.pos[0] > max[0]) {
		coord[0]	= max[0];
		Inside		= FALSE;
		if(uf(ray.inv_dir[0]))	MaxT[0] = (max[0] - ray.pos[0]) * ray.inv_dir[0]; // Calculate T distances to candidate planes
	}
	if(ray.pos[1] < min[1]) {
		coord[1]	= min[1];
		Inside		= FALSE;
		if(uf(ray.inv_dir[1]))	MaxT[1] = (min[1] - ray.pos[1]) * ray.inv_dir[1]; // Calculate T distances to candidate planes
	} else if(ray.pos[1] > max[1]) {
		coord[1]	= max[1];
		Inside		= FALSE;
		if(uf(ray.inv_dir[1]))	MaxT[1] = (max[1] - ray.pos[1]) * ray.inv_dir[1]; // Calculate T distances to candidate planes
	}
	if(ray.pos[2] < min[2]) {
		coord[2]	= min[2];
		Inside		= FALSE;
		if(uf(ray.inv_dir[2]))	MaxT[2] = (min[2] - ray.pos[2]) * ray.inv_dir[2]; // Calculate T distances to candidate planes
	} else if(ray.pos[2] > max[2]) {
		coord[2]	= max[2];
		Inside		= FALSE;
		if(uf(ray.inv_dir[2]))	MaxT[2] = (max[2] - ray.pos[2]) * ray.inv_dir[2]; // Calculate T distances to candidate planes
	}

	// Ray ray.pos inside bounding box
	if(Inside)		{
		coord		= ray.pos;
		return		true;
	}

	// Get largest of the maxT's for final choice of intersection
	u32 WhichPlane = 0;
	if	(MaxT[1] > MaxT[0])				WhichPlane = 1;
	if	(MaxT[2] > MaxT[WhichPlane])	WhichPlane = 2;

	// Check final candidate actually inside box (if max < 0)
	if(uf(MaxT[WhichPlane])&0x80000000) return false;

	if  (0==WhichPlane)	{	// 1 & 2
		coord[1] = ray.pos[1] + MaxT[0] * ray.fwd_dir[1];
		if((coord[1] < min[1]) || (coord[1] > max[1]))	return false;
		coord[2] = ray.pos[2] + MaxT[0] * ray.fwd_dir[2];
		if((coord[2] < min[2]) || (coord[2] > max[2]))	return false;
		return true;
	}
	if (1==WhichPlane)	{	// 0 & 2
		coord[0] = ray.pos[0] + MaxT[1] * ray.fwd_dir[0];
		if((coord[0] < min[0]) || (coord[0] > max[0]))	return false;
		coord[2] = ray.pos[2] + MaxT[1] * ray.fwd_dir[2];
		if((coord[2] < min[2]) || (coord[2] > max[2]))	return false;
		return true;
	}
	if (2==WhichPlane)	{	// 0 & 1
		coord[0] = ray.pos[0] + MaxT[2] * ray.fwd_dir[0];
		if((coord[0] < min[0]) || (coord[0] > max[0]))	return false;
		coord[1] = ray.pos[1] + MaxT[2] * ray.fwd_dir[1];
		if((coord[1] < min[1]) || (coord[1] > max[1]))	return false;
		return true;
	}
	return false;
}

#ifndef _XBOX
// turn those verbose intrinsics into something readable.
#define loadps(mem)			_mm_load_ps((const float * const)(mem))
#define storess(ss,mem)		_mm_store_ss((float * const)(mem),(ss))
#define minss				_mm_min_ss
#define maxss				_mm_max_ss
#define minps				_mm_min_ps
#define maxps				_mm_max_ps
#define mulps				_mm_mul_ps
#define subps				_mm_sub_ps
#define rotatelps(ps)		_mm_shuffle_ps((ps),(ps), 0x39)	// a,b,c,d -> b,c,d,a
#define muxhps(low,high)	_mm_movehl_ps((low),(high))		// low{a,b,c,d}|high{e,f,g,h} = {c,d,g,h}


static const float flt_plus_inf = -logf(0);	// let's keep C and C++ compilers happy.
static const float _MM_ALIGN16
	ps_cst_plus_inf	[4]	=	{  flt_plus_inf,  flt_plus_inf,  flt_plus_inf,  flt_plus_inf },
	ps_cst_minus_inf[4]	=	{ -flt_plus_inf, -flt_plus_inf, -flt_plus_inf, -flt_plus_inf };

ICF BOOL isect_sse			(const aabb_t &box, const ray_t &ray, float &dist)	{
	// you may already have those values hanging around somewhere
	const __m128
		plus_inf	= loadps(ps_cst_plus_inf),
		minus_inf	= loadps(ps_cst_minus_inf);

	// use whatever's apropriate to load.
	const __m128
		box_min		= loadps(&box.min),
		box_max		= loadps(&box.max),
		pos			= loadps(&ray.pos),
		inv_dir		= loadps(&ray.inv_dir);

	// use a div if inverted directions aren't available
	const __m128 l1 = mulps(subps(box_min, pos), inv_dir);
	const __m128 l2 = mulps(subps(box_max, pos), inv_dir);

	// the order we use for those min/max is vital to filter out
	// NaNs that happens when an inv_dir is +/- inf and
	// (box_min - pos) is 0. inf * 0 = NaN
	const __m128 filtered_l1a = minps(l1, plus_inf);
	const __m128 filtered_l2a = minps(l2, plus_inf);

	const __m128 filtered_l1b = maxps(l1, minus_inf);
	const __m128 filtered_l2b = maxps(l2, minus_inf);

	// now that we're back on our feet, test those slabs.
	__m128 lmax = maxps(filtered_l1a, filtered_l2a);
	__m128 lmin = minps(filtered_l1b, filtered_l2b);

	// unfold back. try to hide the latency of the shufps & co.
	const __m128 lmax0 = rotatelps(lmax);
	const __m128 lmin0 = rotatelps(lmin);
	lmax = minss(lmax, lmax0);
	lmin = maxss(lmin, lmin0);

	const __m128 lmax1 = muxhps(lmax,lmax);
	const __m128 lmin1 = muxhps(lmin,lmin);
	lmax = minss(lmax, lmax1);
	lmin = maxss(lmin, lmin1);

	const BOOL ret = _mm_comige_ss(lmax, _mm_setzero_ps()) & _mm_comige_ss(lmax,lmin);

	storess		(lmin, &dist);
	//storess	(lmax, &rs.t_far);

	return  ret;
}
#endif

template <bool bUseSSE, bool bCull, bool bFirst, bool bNearest>
class _MM_ALIGN16	ray_collider
{
public:
	COLLIDER*		dest;
	TRI*			tris;
	Fvector*		verts;
	
	ray_t			ray;
	float			rRange;
	float			rRange2;

	IC void			_init		(COLLIDER* CL, Fvector* V, TRI* T, const Fvector& C, const Fvector& D, float R)
	{
		dest			= CL;
		tris			= T;
		verts			= V;
		ray.pos.set		(C);
		ray.inv_dir.set	(1.f,1.f,1.f).div(D);
		ray.fwd_dir.set	(D);
		rRange			= R;
		rRange2			= R*R;
		if (!bUseSSE)	{
			// for FPU - zero out inf
			if (_abs(D.x)>flt_eps){}	else ray.inv_dir.x=0;
			if (_abs(D.y)>flt_eps){}	else ray.inv_dir.y=0;
			if (_abs(D.z)>flt_eps){}	else ray.inv_dir.z=0;
		}
	}

	// fpu
	ICF BOOL		_box_fpu	(const Fvector& bCenter, const Fvector& bExtents, Fvector& coord)
	{
		Fbox		BB;
		BB.min.sub	(bCenter,bExtents);
		BB.max.add	(bCenter,bExtents);
        return 		isect_fpu	(BB.min,BB.max,ray,coord);
	}
	#ifndef _XBOX
	// sse
	ICF BOOL		_box_sse	(const Fvector& bCenter, const Fvector& bExtents, float&  dist )
	{
		aabb_t		box;
		box.min.sub (bCenter,bExtents);	box.min.pad = 0;
		box.max.add	(bCenter,bExtents); box.max.pad = 0;
        return 		isect_sse	(box,ray,dist);
	}
	#endif
	
	IC bool			_tri		(u32* p, float& u, float& v, float& range)
	{
		Fvector edge1, edge2, tvec, pvec, qvec;
		float	det,inv_det;
		
		// find vectors for two edges sharing vert0
		Fvector&			p0	= verts[ p[0] ];
		Fvector&			p1	= verts[ p[1] ];
		Fvector&			p2	= verts[ p[2] ];
		edge1.sub			(p1, p0);
		edge2.sub			(p2, p0);
		// begin calculating determinant - also used to calculate U parameter
		// if determinant is near zero, ray lies in plane of triangle
		pvec.crossproduct	(ray.fwd_dir, edge2);
		det = edge1.dotproduct(pvec);
		if (bCull)
		{						
			if (det < EPS)  return false;
			tvec.sub(ray.pos, p0);						// calculate distance from vert0 to ray origin
			u = tvec.dotproduct(pvec);					// calculate U parameter and test bounds
			if (u < 0.f || u > det) return false;
			qvec.crossproduct(tvec, edge1);				// prepare to test V parameter
			v = ray.fwd_dir.dotproduct(qvec);			// calculate V parameter and test bounds
			if (v < 0.f || u + v > det) return false;
			range = edge2.dotproduct(qvec);				// calculate t, scale parameters, ray intersects triangle
			inv_det = 1.0f / det;
			range	*= inv_det;
			u		*= inv_det;
			v		*= inv_det;
		}
		else
		{			
			if (det > -EPS && det < EPS) return false;
			inv_det = 1.0f / det;
			tvec.sub(ray.pos, p0);						// calculate distance from vert0 to ray origin
			u = tvec.dotproduct(pvec)*inv_det;			// calculate U parameter and test bounds
			if (u < 0.0f || u > 1.0f)    return false;
			qvec.crossproduct(tvec, edge1);				// prepare to test V parameter
			v = ray.fwd_dir.dotproduct(qvec)*inv_det;	// calculate V parameter and test bounds
			if (v < 0.0f || u + v > 1.0f) return false;
			range = edge2.dotproduct(qvec)*inv_det;		// calculate t, ray intersects triangle
		}
		return true;
	}
	
	void			_prim		(DWORD prim)
	{
		float	u,v,r;
		if (!_tri(tris[prim].verts, u, v, r))	return;
		if (r<=0 || r>rRange)					return;
		
		if (bNearest)	
		{
			if (dest->r_count())	
			{
				RESULT& R = *dest->r_begin();
				if (r<R.range)	{
					R.id		= prim;
					R.range		= r;
					R.u			= u;
					R.v			= v;
					R.verts	[0]	= verts[tris[prim].verts[0]];
					R.verts	[1]	= verts[tris[prim].verts[1]];
					R.verts	[2]	= verts[tris[prim].verts[2]];
					R.dummy		= tris[prim].dummy;
					rRange		= r;
					rRange2		= r*r;
				}
			} else {
				RESULT& R	= dest->r_add();
				R.id		= prim;
				R.range		= r;
				R.u			= u;
				R.v			= v;
				R.verts	[0]	= verts[tris[prim].verts[0]];
				R.verts	[1]	= verts[tris[prim].verts[1]];
				R.verts	[2]	= verts[tris[prim].verts[2]];
				R.dummy		= tris[prim].dummy;
				rRange		= r;
				rRange2		= r*r;
			}
		} else {
			RESULT& R	= dest->r_add();
			R.id		= prim;
			R.range		= r;
			R.u			= u;
			R.v			= v;
			R.verts	[0]	= verts[tris[prim].verts[0]];
			R.verts	[1]	= verts[tris[prim].verts[1]];
			R.verts	[2]	= verts[tris[prim].verts[2]];
			R.dummy		= tris[prim].dummy;
		}
	}
#ifdef _XBOX
    DWORD vertical_hit;
    float vertical_u, vertical_v;

    void keep_vertical_hit(DWORD prim)
    {
        float u, v, range;
        if (!_tri(tris[prim].verts,u,v,range) || range<=0.f || range>rRange)
            return;
        if (vertical_hit!=DWORD(-1) && !(range<rRange)) return;
        vertical_hit=prim;
        vertical_u=u;
        vertical_v=v;
        rRange=range;
        rRange2=range*range;
    }

    void finish_vertical_down()
    {
        if (vertical_hit==DWORD(-1)) return;
        const TRI& triangle=tris[vertical_hit];
        RESULT& hit=dest->r_add();
        hit.id=vertical_hit;
        hit.range=rRange;
        hit.u=vertical_u;
        hit.v=vertical_v;
        hit.dummy=triangle.dummy;
        for (unsigned corner=0; corner<3; ++corner)
            hit.verts[corner]=verts[triangle.verts[corner]];
    }

    // The ray is strictly vertical. Keep the same positive/negative traversal order,
    // primitive test, distance bound and tie behavior as the general FPU query.
    void init_vertical_down(COLLIDER* target, Fvector* vertices, TRI* triangles,
        const Fvector& origin, float range)
    {
        dest=target;
        verts=vertices;
        tris=triangles;
        ray.pos.set(origin);
        ray.fwd_dir.set(0.f,-1.f,0.f);
        vertical_hit=DWORD(-1);
        rRange=range;
        rRange2=range*range;
    }

    template<bool retain_hit,class Node>
    void stab_vertical_down(Node node)
    {
        const Point& center=cform_bounds(node).mCenter;
        const Point& extents=cform_bounds(node).mExtents;
        if (ray.pos.x<center.x-extents.x || ray.pos.x>center.x+extents.x ||
            ray.pos.z<center.z-extents.z || ray.pos.z>center.z+extents.z ||
            ray.pos.y<center.y-extents.y)
            return;
        const float drop=ray.pos.y-(center.y+extents.y);
        if (drop>0.f && drop*drop>rRange2) return;

        const CFormChildren<Node> children(node);
        if (children.HasLeaf()) {
            if (retain_hit) keep_vertical_hit(children.GetPrimitive());
            else _prim(children.GetPrimitive());
        } else stab_vertical_down<retain_hit>(children.GetPos());
        if (children.HasLeaf2()) {
            if (retain_hit) keep_vertical_hit(children.GetPrimitive2());
            else _prim(children.GetPrimitive2());
        } else stab_vertical_down<retain_hit>(children.GetNeg());
    }
    template<bool retain_hit>
    void walk_vertical_down(const AABBNoLeafTree& tree)
    {
        if (tree.GetPacked()) stab_vertical_down<retain_hit>(cform_cache::Cursor(tree.GetPacked()));
        else stab_vertical_down<retain_hit>(tree.GetNodes());
    }
#endif
	template<class Node>
	void _stab(Node node)
	{
		// Actual ray/aabb test
		#ifndef _XBOX
		if (bUseSSE)			{
			// use SSE
			float		d;
			if (!_box_sse((Fvector&)cform_bounds(node).mCenter,(Fvector&)cform_bounds(node).mExtents,d))	return;
			if (d>rRange)																	return;
		} else
		#endif
		{
			// use FPU
			Fvector		P;
			if (!_box_fpu((Fvector&)cform_bounds(node).mCenter,(Fvector&)cform_bounds(node).mExtents,P))	return;
			if (P.distance_to_sqr(ray.pos)>rRange2)											return;
		}
		
		// 1st chield
		const CFormChildren<Node> children(node);
		if (children.HasLeaf())	_prim	(children.GetPrimitive());
		else					_stab	(children.GetPos());
		
		// Early exit for "only first"
		if (bFirst && dest->r_count())														return;
		
		// 2nd chield
		if (children.HasLeaf2())	_prim	(children.GetPrimitive2());
		else					_stab	(children.GetNeg());
	}
};

#ifdef _XBOX
// For a steep ray, X and Z are affine functions of Y. If the ray's projection
// misses a node on either transverse axis, no triangle below that node can hit.
class rain_ray_collider : public ray_collider<false,true,false,true>
{
    float slope_x, slope_z, abs_x, abs_z, lowest_y;
    u32 nearest_id;
    float nearest_u, nearest_v;

    void test_triangle(u32 id)
    {
        float u, v, distance;
        if (!_tri(tris[id].verts,u,v,distance) || distance<=0.f || distance>=rRange)
            return;
        rRange=distance;
        lowest_y=ray.pos.y+ray.fwd_dir.y*distance;
        nearest_id=id;
        nearest_u=u;
        nearest_v=v;
    }

    template<class Node>
    void visit(Node node)
    {
        const Point& c=cform_bounds(node).mCenter;
        const Point& e=cform_bounds(node).mExtents;
        const float guard=.01f; // widen the broad phase at grazing box boundaries
        if (c.y-e.y>ray.pos.y+guard || c.y+e.y<lowest_y-guard)
            return;
        const float y=c.y-ray.pos.y;
        if (_abs((c.x-ray.pos.x)-y*slope_x)>e.x+e.y*abs_x+guard ||
            _abs((c.z-ray.pos.z)-y*slope_z)>e.z+e.y*abs_z+guard)
            return;

        const CFormChildren<Node> children(node);
        if (children.HasLeaf()) test_triangle(children.GetPrimitive());
        else visit(children.GetPos());
        if (children.HasLeaf2()) test_triangle(children.GetPrimitive2());
        else visit(children.GetNeg());
    }

public:
    void query(COLLIDER* target, Fvector* vertices, TRI* triangles, const AABBNoLeafTree& tree,
               const Fvector& origin, const Fvector& direction, float limit)
    {
        verts=vertices;
        tris=triangles;
        ray.pos.set(origin);
        ray.fwd_dir.set(direction);
        rRange=limit;
        slope_x=direction.x/direction.y;
        slope_z=direction.z/direction.y;
        abs_x=_abs(slope_x);
        abs_z=_abs(slope_z);
        lowest_y=origin.y+direction.y*limit;
        nearest_id=u32(-1);
        if (tree.GetPacked()) visit(cform_cache::Cursor(tree.GetPacked()));
        else visit(tree.GetNodes());
        if (nearest_id!=u32(-1)) {
            const TRI& tri=tris[nearest_id];
            RESULT& hit=target->r_add();
            hit.id=nearest_id;
            hit.range=rRange;
            hit.u=nearest_u;
            hit.v=nearest_v;
            hit.dummy=tri.dummy;
            for (unsigned i=0; i<3; ++i)
                hit.verts[i]=verts[tri.verts[i]];
        }
    }
};
#endif


#ifdef _XBOX
namespace {
    volatile LONG vertical_queries, vertical_checks, vertical_mismatches;
    bool vertical_enabled = true;
    bool vertical_audit_enabled = false;
    bool write_nearest_once = true;
}
extern "C" void xr_cordon_vertical_totals(u64* out) {
    out[0]=u32(InterlockedCompareExchange(&vertical_queries,0,0));
    out[1]=u32(InterlockedCompareExchange(&vertical_checks,0,0));
    out[2]=u32(InterlockedCompareExchange(&vertical_mismatches,0,0));
}
extern "C" void xr_cordon_vertical_enable(bool value) { vertical_enabled = value; }
extern "C" void xr_cordon_vertical_audit(bool value) { vertical_audit_enabled = value; }
extern "C" void xr_cordon_vertical_write_once(bool value) { write_nearest_once = value; }
#endif

void	COLLIDER::ray_query	(const MODEL *m_def, const Fvector& r_start,  const Fvector& r_dir, float r_range)
{
	m_def->syncronize		();

	// Get nodes
	const AABBNoLeafTree* T = (const AABBNoLeafTree*)m_def->tree->GetTree();
	r_clear					();
#ifdef _XBOX
    if (vertical_enabled && ray_mode==OPT_ONLYNEAREST && r_dir.x==0.f && r_dir.y==-1.f && r_dir.z==0.f && r_range>0.f && _valid(r_start)) {
        ray_collider<false,false,false,true> vertical;
        vertical.init_vertical_down(this,m_def->verts,m_def->tris,r_start,r_range);
        if (write_nearest_once) {
            vertical.walk_vertical_down<true>(*T);
            vertical.finish_vertical_down();
        } else vertical.walk_vertical_down<false>(*T);
        if (vertical_audit_enabled && 0 == (InterlockedIncrement(&vertical_queries) & 127)) {
            InterlockedIncrement(&vertical_checks);
            const bool fast_hit = r_count()!=0;
            RESULT fast;
            if (fast_hit) fast=*r_begin();
            r_clear();
            ray_collider<false,false,false,true> original;
            original._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
            cform_walk(original,*T);
            const bool actual_hit = r_count()!=0;
            if (fast_hit != actual_hit || (actual_hit && (fast.id!=r_begin()->id || fast.range!=r_begin()->range ||
                fast.u!=r_begin()->u || fast.v!=r_begin()->v)))
                InterlockedIncrement(&vertical_mismatches);
        }
        return;
    }
    if (ray_mode==(OPT_CULL | OPT_ONLYNEAREST | rain_ray_xbox) &&
        r_dir.y<-.95f && _abs(r_dir.x)<=.25f && _abs(r_dir.z)<=.25f &&
        r_range>0.f && r_range<=50.f) {
        rain_ray_collider rain;
        rain.query(this,m_def->verts,m_def->tris,*T,r_start,r_dir,r_range);
        return;
    }
#endif

	
	#ifndef _XBOX
	if (CPU::ID.feature&_CPU_FEATURE_SSE)	{
		// SSE
		// Binary dispatcher
		if (ray_mode&OPT_CULL)		{
			if (ray_mode&OPT_ONLYFIRST)		{
				if (ray_mode&OPT_ONLYNEAREST)		{
					ray_collider<true,true,true,true>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				} else {
					ray_collider<true,true,true,false>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				}
			} else {
				if (ray_mode&OPT_ONLYNEAREST)		{
					ray_collider<true,true,false,true>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				} else {
					ray_collider<true,true,false,false>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				}
			}
		} else {
			if (ray_mode&OPT_ONLYFIRST)		{
				if (ray_mode&OPT_ONLYNEAREST)		{
					ray_collider<true,false,true,true>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				} else {
					ray_collider<true,false,true,false>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				}
			} else {
				if (ray_mode&OPT_ONLYNEAREST)		{
					ray_collider<true,false,false,true>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				} else {
					ray_collider<true,false,false,false>	RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				}
			}
		}
	} else
	#endif
	{
		// FPU
		// Binary dispatcher
		if (ray_mode&OPT_CULL)		{
			if (ray_mode&OPT_ONLYFIRST)		{
				if (ray_mode&OPT_ONLYNEAREST)		{
					ray_collider<false,true,true,true>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				} else {
					ray_collider<false,true,true,false>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				}
			} else {
				if (ray_mode&OPT_ONLYNEAREST)		{
					ray_collider<false,true,false,true>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				} else {
					ray_collider<false,true,false,false>	RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				}
			}
		} else {
			if (ray_mode&OPT_ONLYFIRST)		{
				if (ray_mode&OPT_ONLYNEAREST)		{
					ray_collider<false,false,true,true>		RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				} else {
					ray_collider<false,false,true,false>	RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				}
			} else {
				if (ray_mode&OPT_ONLYNEAREST)		{
					ray_collider<false,false,false,true>	RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				} else {
					ray_collider<false,false,false,false>	RC;
					RC._init(this,m_def->verts,m_def->tris,r_start,r_dir,r_range);
					cform_walk(RC,*T);
				}
			}
		}
	}
}

