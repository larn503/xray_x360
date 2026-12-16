// HOM.cpp: implementation of the CHOM class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "../Frustum.h"
#include "hom_record_le.h"
#include "../vis_common.h"
#endif
#include "HOM.h"
#include "occRasterizer.h"
#include "../GameFont.h"
 
float	psOSSR		= .001f;

void __stdcall	CHOM::MT_RENDER()
{
	MT.Enter					();
	bool b_main_menu_is_active = (g_pGamePersistent->m_pMainMenu && g_pGamePersistent->m_pMainMenu->IsActive() );
	if (MT_frame_rendered!=Device.dwFrame && !b_main_menu_is_active)
	{
		CFrustum					ViewBase;
		ViewBase.CreateFromMatrix	(Device.mFullTransform, FRUSTUM_P_LRTB + FRUSTUM_P_FAR);
		Enable						();
		Render						(ViewBase);
	}
	MT.Leave					();
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CHOM::CHOM()
{
	bEnabled		= FALSE;
	m_pModel		= 0;
	m_pTris			= 0;
#ifdef DEBUG
	Device.seqRender.Add(this,REG_PRIORITY_LOW-1000);
#endif
}

CHOM::~CHOM()
{
#ifdef DEBUG
	Device.seqRender.Remove(this);
#endif
}

#pragma pack(push,4)
struct HOM_poly			
{
	Fvector	v1,v2,v3;
	u32		flags;
};
#pragma pack(pop)

IC float	Area		(Fvector& v0, Fvector& v1, Fvector& v2)
{
	float	e1 = v0.distance_to(v1);
	float	e2 = v0.distance_to(v2);
	float	e3 = v1.distance_to(v2);
	
	float	p  = (e1+e2+e3)/2.f;
	return	_sqrt( p*(p-e1)*(p-e2)*(p-e3) );
}

void CHOM::Load			()
{
	// Find and open file
	string_path		fName;
	FS.update_path	(fName,"$level$","level.hom");
	if (!FS.exist(fName))
	{
		Msg		(" WARNING: Occlusion map '%s' not found.",fName);
		return;
	}
	Msg	("* Loading HOM: %s",fName);
	
	IReader* fs				= FS.r_open(fName);
#ifdef _XBOX
    R_ASSERT2(fs,"Native HOM reader unavailable");
#endif
	IReader* S				= fs->open_chunk(1);
#ifdef _XBOX
    unsigned native_records=0,native_bad_record=0,native_bad_field=0;const char* native_error=0;
    if(!S || !XrHOM::records(S->pointer(),S->length(),native_records,native_error,native_bad_record,native_bad_field)){
        Msg("XBOX_HOM_REJECT reason=%s record=%u field=%u",native_error?native_error:"missing_chunk",native_bad_record,native_bad_field);
        if(S)S->close();FS.r_close(fs);FATAL("Invalid native HOM records");return;
    }
    const u32 native_crc=crc32(S->pointer(),S->length());unsigned native_invalid=0;
#endif

	// Load tris and merge them
	CDB::Collector		CL;
	while (!S->eof())
	{
		HOM_poly				P;
#ifdef _XBOX
        u8 native_record[40];S->r(native_record,sizeof(native_record));XrHOM::Record decoded;
        R_ASSERT2(XrHOM::decode(native_record,sizeof(native_record),&decoded,native_error),"Native HOM record changed after preflight");
        P.v1.set(decoded.vertices[0],decoded.vertices[1],decoded.vertices[2]);
        P.v2.set(decoded.vertices[3],decoded.vertices[4],decoded.vertices[5]);
        P.v3.set(decoded.vertices[6],decoded.vertices[7],decoded.vertices[8]);P.flags=decoded.flags;
#else
		S->r					(&P,sizeof(P));
#endif
		CL.add_face_packed_D	(P.v1,P.v2,P.v3,P.flags,0.01f);
	}
	
	// Determine adjacency
	xr_vector<u32>		adjacency;
	CL.calc_adjacency	(adjacency);

	// Create RASTER-triangles
	m_pTris				= xr_alloc<occTri>	(u32(CL.getTS()));
	for (u32 it=0; it<CL.getTS(); it++)
	{
		CDB::TRI&	clT = CL.getT()[it];
		occTri&		rT	= m_pTris[it];
		Fvector&	v0	= CL.getV()[clT.verts[0]];
		Fvector&	v1	= CL.getV()[clT.verts[1]];
		Fvector&	v2	= CL.getV()[clT.verts[2]];
		rT.adjacent[0]	= (0xffffffff==adjacency[3*it+0])?((occTri*) (-1)):(m_pTris+adjacency[3*it+0]);
		rT.adjacent[1]	= (0xffffffff==adjacency[3*it+1])?((occTri*) (-1)):(m_pTris+adjacency[3*it+1]);
		rT.adjacent[2]	= (0xffffffff==adjacency[3*it+2])?((occTri*) (-1)):(m_pTris+adjacency[3*it+2]);
		rT.flags		= clT.dummy;
		rT.area			= Area	(v0,v1,v2);
		if (rT.area<EPS_L)	{
#ifdef _XBOX
            ++native_invalid;
#endif
			Msg	("! Invalid HOM triangle (%f,%f,%f)-(%f,%f,%f)-(%f,%f,%f)",VPUSH(v0),VPUSH(v1),VPUSH(v2));
		}
		rT.plane.build	(v0,v1,v2);
		rT.skip			= 0;
		rT.center.add(v0,v1).add(v2).div(3.f);
	}

	// Create AABB-tree
	m_pModel			= xr_new<CDB::MODEL> ();
	m_pModel->build		(CL.getV(),int(CL.getVS()),CL.getT(),int(CL.getTS()));
#ifdef _XBOX
    Fbox native_bounds;native_bounds.invalidate();
    for(u32 i=0;i<CL.getVS();++i){R_ASSERT2(_valid(CL.getV()[i]),"Native HOM nonfinite output vertex");native_bounds.modify(CL.getV()[i]);}
    Msg("XBOX_HOM_IMPORT records=%u crc=%08x vertices=%u triangles=%u invalid=%u min=%.9g,%.9g,%.9g max=%.9g,%.9g,%.9g",native_records,native_crc,CL.getVS(),CL.getTS(),native_invalid,native_bounds.min.x,native_bounds.min.y,native_bounds.min.z,native_bounds.max.x,native_bounds.max.y,native_bounds.max.z);
#endif
	bEnabled			= TRUE;
	S->close			();
	FS.r_close			(fs);
}

void CHOM::Unload		()
{
#ifdef _XBOX
    MT.Enter();
    Msg("XBOX_HOM_QUERY_STORAGE_RELEASE rows=%d",xrc.r_count());
    xrc.r_free();
#endif

	xr_delete			(m_pModel);
	xr_free				(m_pTris);
	bEnabled			= FALSE;
#ifdef _XBOX
    MT.Leave();
#endif
}

class	pred_fb	{
public:
	occTri*		m_pTris	;
	Fvector		camera	;
public:
	pred_fb		(occTri* _t) : m_pTris(_t)	{}
	pred_fb		(occTri* _t, Fvector& _c) : m_pTris(_t), camera(_c)	{}
	ICF bool	operator()		(const CDB::RESULT& _1, const CDB::RESULT& _2) const {
		occTri&	t0	= m_pTris	[_1.id];
		occTri&	t1	= m_pTris	[_2.id];
		return	camera.distance_to_sqr(t0.center) < camera.distance_to_sqr(t1.center);
	}
	ICF bool	operator()		(const CDB::RESULT& _1)	const {
		occTri&	T	= m_pTris	[_1.id];
		return	T.skip>Device.dwFrame;
	}
};

void CHOM::Render_DB			(CFrustum& base)
{
	// Query DB
	xrc.frustum_options			(0);
	xrc.frustum_query			(m_pModel,base);
	if (0==xrc.r_count())		return;

	// Prepare
	CDB::RESULT*	it			= xrc.r_begin	();
	CDB::RESULT*	end			= xrc.r_end		();
	
	Fvector			COP			= Device.vCameraPosition;
	end				= std::remove_if	(it,end,pred_fb(m_pTris));
	std::sort		(it,end,pred_fb(m_pTris,COP));

	float			view_dim	= occ_dim_0;
	Fmatrix			m_viewport		= {
		view_dim/2.f,			0.0f,					0.0f,		0.0f,
		0.0f,					-view_dim/2.f,			0.0f,		0.0f,
		0.0f,					0.0f,					1.0f,		0.0f,
		view_dim/2.f + 0 + 0,	view_dim/2.f + 0 + 0,	0.0f,		1.0f
	};
	Fmatrix			m_viewport_01	= {
		1.f/2.f,			0.0f,				0.0f,		0.0f,
		0.0f,				-1.f/2.f,			0.0f,		0.0f,
		0.0f,				0.0f,				1.0f,		0.0f,
		1.f/2.f + 0 + 0,	1.f/2.f + 0 + 0,	0.0f,		1.0f
	};
	m_xform.mul					(m_viewport,	Device.mFullTransform);
	m_xform_01.mul				(m_viewport_01,	Device.mFullTransform);

	// Build frustum with near plane only
	CFrustum					clip;
	clip.CreateFromMatrix		(Device.mFullTransform,FRUSTUM_P_NEAR);
	sPoly						src,dst;
	u32		_frame				= Device.dwFrame	;
#ifdef DEBUG
	tris_in_frame				= xrc.r_count();
	tris_in_frame_visible		= 0;
#endif

	// Perfrom selection, sorting, culling
	for (; it!=end; it++)
	{
		// Control skipping
		occTri& T			= m_pTris	[it->id];
		u32	next			= _frame + ::Random.randI(3,10);

		// Test for good occluder - should be improved :)
		if (!(T.flags || (T.plane.classify(COP)>0)))	
		{ T.skip=next; continue; }

		// Access to triangle vertices
		CDB::TRI& t		= m_pModel->get_tris()	[it->id];
		Fvector*  v		= m_pModel->get_verts();
		src.clear		();	dst.clear	();
		src.push_back	(v[t.verts[0]]);
		src.push_back	(v[t.verts[1]]);
		src.push_back	(v[t.verts[2]]);
		sPoly* P =		clip.ClipPoly	(src,dst);
		if (0==P)		{ T.skip=next; continue; }

		// XForm and Rasterize
#ifdef DEBUG
		tris_in_frame_visible	++;
#endif
		u32		pixels			= 0;
		int		limit			= int(P->size())-1;
		for (int v=1; v<limit; v++)	{
			m_xform.transform	(T.raster[0],(*P)[0]);
			m_xform.transform	(T.raster[1],(*P)[v+0]);
			m_xform.transform	(T.raster[2],(*P)[v+1]);
			pixels	+=			Raster.rasterize(&T);
		}
		if (0==pixels)	{ T.skip=next; continue; }
	}
}

void CHOM::Render		(CFrustum& base)
{
	if (!bEnabled)		return;
	
	Device.Statistic->RenderCALC_HOM.Begin	();
	Raster.clear		();
	Render_DB			(base);
	Raster.propagade	();
	MT_frame_rendered	= Device.dwFrame;
	Device.Statistic->RenderCALC_HOM.End	();
}

ICF	BOOL	xform_b0	(Fvector2& min, Fvector2& max, float& minz, Fmatrix& X, float _x, float _y, float _z)
{
	float z		= _x*X._13 + _y*X._23 + _z*X._33 + X._43;			if (z<EPS) return TRUE;
	float iw	= 1.f/(_x*X._14 + _y*X._24 + _z*X._34 + X._44);		
	min.x=max.x	= (_x*X._11 + _y*X._21 + _z*X._31 + X._41)*iw;
	min.y=max.y	= (_x*X._12 + _y*X._22 + _z*X._32 + X._42)*iw;	
	minz		= 0.f+z*iw;
	return FALSE;
}
ICF	BOOL	xform_b1	(Fvector2& min, Fvector2& max, float& minz, Fmatrix& X, float _x, float _y, float _z)
{
	float t;
	float z		= _x*X._13 + _y*X._23 + _z*X._33 + X._43;		if (z<EPS)	return TRUE;
	float iw	= 1.f/(_x*X._14 + _y*X._24 + _z*X._34 + X._44);
	t 			= (_x*X._11 + _y*X._21 + _z*X._31 + X._41)*iw;	if (t<min.x) min.x=t; else if (t>max.x) max.x=t;
	t			= (_x*X._12 + _y*X._22 + _z*X._32 + X._42)*iw;	if (t<min.y) min.y=t; else if (t>max.y) max.y=t;
	t			= 0.f+z*iw;										if (t<minz)	 minz =t;
	return FALSE;
}
IC	BOOL	_visible	(Fbox& B, Fmatrix& m_xform_01)
{
	// Find min/max points of xformed-box
	Fvector2	min,max;
	float		z;
	if (xform_b0(min,max,z,m_xform_01,B.min.x, B.min.y, B.min.z)) return TRUE;
	if (xform_b1(min,max,z,m_xform_01,B.min.x, B.min.y, B.max.z)) return TRUE;
	if (xform_b1(min,max,z,m_xform_01,B.max.x, B.min.y, B.max.z)) return TRUE;
	if (xform_b1(min,max,z,m_xform_01,B.max.x, B.min.y, B.min.z)) return TRUE;
	if (xform_b1(min,max,z,m_xform_01,B.min.x, B.max.y, B.min.z)) return TRUE;
	if (xform_b1(min,max,z,m_xform_01,B.min.x, B.max.y, B.max.z)) return TRUE;
	if (xform_b1(min,max,z,m_xform_01,B.max.x, B.max.y, B.max.z)) return TRUE;
	if (xform_b1(min,max,z,m_xform_01,B.max.x, B.max.y, B.min.z)) return TRUE;
	return Raster.test	(min.x,min.y,max.x,max.y,z);
}

BOOL CHOM::visible		(Fbox3& B)
{
	if (!bEnabled)							return TRUE;
	if (B.contains(Device.vCameraPosition))	return TRUE;
	return _visible		(B,m_xform_01)		;
}

BOOL CHOM::visible		(Fbox2& B, float depth)
{
	if (!bEnabled)		return TRUE;
	return Raster.test	(B.min.x,B.min.y,B.max.x,B.max.y,depth);
}

BOOL CHOM::visible		(vis_data& vis)
{
	if (Device.dwFrame<vis.hom_frame)	return TRUE;				// not at this time :)
	if (!bEnabled)						return TRUE;				// return - everything visible
	
	// Now, the test time comes
	// 0. The object was hidden, and we must prove that each frame	- test		| frame-old, tested-new, hom_res = false;
	// 1. The object was visible, but we must to re-check it		- test		| frame-new, tested-???, hom_res = true;
	// 2. New object slides into view								- delay test| frame-old, tested-old, hom_res = ???;
	u32 frame_current	= Device.dwFrame;
	// u32	frame_prev		= frame_current-1;

#ifdef DEBUG
	Device.Statistic->RenderCALC_HOM.Begin	();
#endif
	BOOL result			= _visible			(vis.box,m_xform_01);
	u32  delay			= 1;
	if (result)
	{
		// visible	- delay next test
		delay			= ::Random.randI	(5*2,5*5);
	} else {
		// hidden	- shedule to next frame
	}
	vis.hom_frame			= frame_current + delay;
	vis.hom_tested			= frame_current	;
#ifdef DEBUG
	Device.Statistic->RenderCALC_HOM.End	();
#endif

	return result;
}

BOOL CHOM::visible		(sPoly& P)
{
	if (!bEnabled)		return TRUE;

	// Find min/max points of xformed-box
	Fvector2	min,max;
	float		z;
	
	if (xform_b0(min,max,z,m_xform_01,P.front().x,P.front().y,P.front().z)) return TRUE;
	for (u32 it=1; it<P.size(); it++)
		if (xform_b1(min,max,z,m_xform_01,P[it].x,P[it].y,P[it].z)) return TRUE;
	return Raster.test	(min.x,min.y,max.x,max.y,z);
}

void CHOM::Disable		()
{
	bEnabled			= FALSE;
}

void CHOM::Enable		()
{
	bEnabled			= m_pModel?TRUE:FALSE;
}

#ifdef DEBUG
void CHOM::OnRender	()
{
	if (psDeviceFlags.is(rsOcclusionDraw)){
		if (m_pModel){
			DEFINE_VECTOR		(FVF::L,LVec,LVecIt);
			static LVec	poly;	poly.resize(m_pModel->get_tris_count()*3);
			static LVec	line;	line.resize(m_pModel->get_tris_count()*6);
			for (int it=0; it<m_pModel->get_tris_count(); it++){
				CDB::TRI* T		= m_pModel->get_tris()+it;
				Fvector* verts	= m_pModel->get_verts();
				poly[it*3+0].set(*(verts+T->verts[0]),0x80FFFFFF);
				poly[it*3+1].set(*(verts+T->verts[1]),0x80FFFFFF);
				poly[it*3+2].set(*(verts+T->verts[2]),0x80FFFFFF);
				line[it*6+0].set(*(verts+T->verts[0]),0xFFFFFFFF);
				line[it*6+1].set(*(verts+T->verts[1]),0xFFFFFFFF);
				line[it*6+2].set(*(verts+T->verts[1]),0xFFFFFFFF);
				line[it*6+3].set(*(verts+T->verts[2]),0xFFFFFFFF);
				line[it*6+4].set(*(verts+T->verts[2]),0xFFFFFFFF);
				line[it*6+5].set(*(verts+T->verts[0]),0xFFFFFFFF);
			}
			RCache.set_xform_world(Fidentity);
			// draw solid
			Device.SetNearer(TRUE);
			RCache.set_Shader	(Device.m_SelectionShader);
			RCache.dbg_Draw		(D3DPT_TRIANGLELIST,&*poly.begin(),poly.size()/3);
			Device.SetNearer(FALSE);
			// draw wire
			if (bDebug){
				RImplementation.rmNear();
			}else{
				Device.SetNearer(TRUE);
			}
			RCache.set_Shader	(Device.m_SelectionShader);
			RCache.dbg_Draw		(D3DPT_LINELIST,&*line.begin(),line.size()/2);
			if (bDebug){
				RImplementation.rmNormal();
			}else{
				Device.SetNearer(FALSE);
			}
		}
	}
}
void CHOM::stats()
{
	if (m_pModel){
		CGameFont& F		= *Device.Statistic->Font();
		F.OutNext			(" **** HOM-occ ****");
		F.OutNext			("  visible:  %2d", tris_in_frame_visible);
		F.OutNext			("  frustum:  %2d", tris_in_frame);
		F.OutNext			("    total:  %2d", m_pModel->get_tris_count());
	}
}
#endif
