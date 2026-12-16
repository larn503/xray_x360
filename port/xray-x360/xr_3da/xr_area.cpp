#include "stdafx.h"
#include "igame_level.h"

#include "xr_area.h"
#include "xr_object.h"
#include "xrLevel.h"
#include "feel_sound.h"
#include "x_ray.h"
#include "GameFont.h"
#ifdef _XBOX
#include "xr_cform_stream_xbox.h"
#include "../xrCDB/xrCDB_owned_xbox.h"
#endif

using namespace	collide;

extern	BOOL g_bLoaded;

void	IGame_Level::SoundEvent_Register	( ref_sound_data_ptr S, float range )
{
	if (!g_bLoaded)									return;
	if (!S)											return;
	if (S->g_object && S->g_object->getDestroy())	{S->g_object=0; return;}
	if (0==S->feedback)								return;

	clamp					(range,0.1f,500.f);

	const CSound_params* p	= S->feedback->get_params();
	Fvector snd_position	= p->position;
	if(S->feedback->is_2D()){
		snd_position.add	(Sound->listener_position());
	}

	VERIFY					(p && _valid(range) );
	range					= _min(range,p->max_ai_distance);
	VERIFY					(_valid(snd_position));
	VERIFY					(_valid(p->max_ai_distance));
	VERIFY					(_valid(p->volume));

	// Query objects
	Fvector					bb_size	=	{range,range,range};
	g_SpatialSpace->q_box	(snd_ER,0,STYPE_REACTTOSOUND,snd_position,bb_size);

	// Iterate
	xr_vector<ISpatial*>::iterator	it	= snd_ER.begin	();
	xr_vector<ISpatial*>::iterator	end	= snd_ER.end	();
	for (; it!=end; it++)	{
		Feel::Sound* L		= (*it)->dcast_FeelSound	();
		if (0==L)			continue;
		CObject* CO = (*it)->dcast_CObject();	VERIFY(CO);
		if (CO->getDestroy()) continue;

		// Energy and signal
		VERIFY				(_valid((*it)->spatial.sphere.P));
		float dist			= snd_position.distance_to((*it)->spatial.sphere.P);
		if (dist>p->max_ai_distance) continue;
		VERIFY				(_valid(dist));
		VERIFY2				(!fis_zero(p->max_ai_distance), S->handle->file_name());
		float Power			= (1.f-dist/p->max_ai_distance)*p->volume;
		VERIFY				(_valid(Power));
		if (Power>EPS_S)	{
			float occ		= Sound->get_occlusion_to((*it)->spatial.sphere.P,snd_position);
			VERIFY			(_valid(occ))	;
			Power			*= occ;
			if (Power>EPS_S)	{
				_esound_delegate	D	=	{ L, S, Power };
				snd_Events.push_back	(D)	;
			}
		}
	}
	snd_ER.clear_not_free	();
}

void	IGame_Level::SoundEvent_Dispatch	( )
{
	while	(!snd_Events.empty())	{
		_esound_delegate&	D	= snd_Events.back	();
		VERIFY				(D.dest && D.source);
		if (D.source->feedback)	{
			D.dest->feel_sound_new	(
				D.source->g_object,
				D.source->g_type,
				D.source->g_userdata,
				D.source->feedback->get_params()->position,
				D.power
				);
		}
		snd_Events.pop_back		();
	}
}

void __stdcall _sound_event		(ref_sound_data_ptr S, float range)
{
	if ( g_pGameLevel && S && S->feedback )	g_pGameLevel->SoundEvent_Register	(S,range);
}

//----------------------------------------------------------------------
// Class	: CObjectSpace
// Purpose	: stores space slots
//----------------------------------------------------------------------
CObjectSpace::CObjectSpace	( )
#ifdef PROFILE_CRITICAL_SECTIONS
	:Lock(MUTEX_PROFILE_ID(CObjectSpace::Lock))
#endif // PROFILE_CRITICAL_SECTIONS
{
#ifdef DEBUG
	sh_debug.create				("debug\\wireframe","$null");
#endif
	m_BoundingVolume.invalidate	();
}
//----------------------------------------------------------------------
CObjectSpace::~CObjectSpace	( )
{
	Sound->set_geometry_occ		(NULL);
	Sound->set_handler			(NULL);
#ifdef DEBUG
	sh_debug.destroy			();
#endif
}
//----------------------------------------------------------------------
#ifdef _XBOX
int	CObjectSpace::GetNearest	( xr_vector<CObject*>&	q_nearest, const Fvector &point, float range, CObject* ignore_object )
#else
IC int	CObjectSpace::GetNearest	( xr_vector<CObject*>&	q_nearest, const Fvector &point, float range, CObject* ignore_object )
#endif
{
	// Query objects
	q_nearest.clear_not_free		( );
	Fsphere				Q;	Q.set	(point,range);
	Fvector				B;	B.set	(range,range,range);
	g_SpatialSpace->q_box(r_spatial,0,STYPE_COLLIDEABLE,point,B);

	// Iterate
	xr_vector<ISpatial*>::iterator	it	= r_spatial.begin	();
	xr_vector<ISpatial*>::iterator	end	= r_spatial.end		();
	for (; it!=end; it++)		{
		CObject* O				= (*it)->dcast_CObject		();
		if (0==O)				continue;
		if (O==ignore_object)	continue;
		Fsphere mS				= { O->spatial.sphere.P, O->spatial.sphere.R	};
		if (Q.intersect(mS))	q_nearest.push_back(O);
	}

	return q_nearest.size();
}
//----------------------------------------------------------------------
#ifdef _XBOX
int   CObjectSpace::GetNearest( xr_vector<CObject*>&	q_nearest, ICollisionForm* obj, float range)
#else
IC int   CObjectSpace::GetNearest( xr_vector<CObject*>&	q_nearest, ICollisionForm* obj, float range)
#endif
{
	CObject*	O		= obj->Owner	();
	return				GetNearest( q_nearest, O->spatial.sphere.P, range + O->spatial.sphere.R, O );
}

//----------------------------------------------------------------------
static void __stdcall	build_callback	(Fvector* V, int Vcnt, CDB::TRI* T, int Tcnt, void* params)
{
	g_pGameLevel->Load_GameSpecific_CFORM( T, Tcnt );
#ifdef _XBOX
	// The model owns both arrays. Only decoder scratch remains in the loader.
	static_cast<xr_xbox_cform::geometry*>(params)->release_inputs();
#endif
}
void CObjectSpace::Load	()
{
#ifdef _XBOX
	CStreamReader*	F = FS.rs_open("$level$", "level.cform");
	R_ASSERT2(F, "Xbox level.cform stream is unavailable");
	xr_xbox_cform::geometry G;
	const u32 file_bytes=F->length();
	const char* failure = xr_xbox_cform::load(*F, G, xr_xbox_cform::campaign_max_bytes);
	FS.r_close(F);
	R_ASSERT2(!failure, failure);
	R_ASSERT2(xr_xbox_cform::host_payload_layout(), "Xbox CFORM payload layout changed");
	xr_xbox_cform::convert_payloads_for_model(G);
	MEMORYSTATUS memory;
	memory.dwLength=sizeof(memory);
	GlobalMemoryStatus(&memory);
	Msg("XBOX_CFORM_BUILD_BEGIN bytes=%u vertices=%u triangles=%u available=%u",
		file_bytes,G.vert_count,G.tri_count,u32(memory.dwAvailPhys));
	const Fvector* const decoded_verts = G.verts;
	const CDB::TRI* const decoded_tris = G.tris;
	CDB::build_owned(Static, G.verts, int(G.vert_count), G.tris, int(G.tri_count), build_callback, &G);
	Static.syncronize();
	R_ASSERT2(Static.get_verts() == decoded_verts && Static.get_tris() == decoded_tris &&
		!G.verts && !G.tris && !G.scratch, "Xbox collision model transfer failed");
	Msg("XBOX_CFORM_TRANSFER vertices=%u triangles=%u copy_bytes_avoided=%u",
		G.vert_count, G.tri_count, u32(G.vert_count*sizeof(Fvector) + G.tri_count*sizeof(CDB::TRI)));
	GlobalMemoryStatus(&memory);
	Msg("XBOX_CFORM_BUILD_DONE model_bytes=%u available=%u",Static.memory(),u32(memory.dwAvailPhys));
	m_BoundingVolume.set(G.bounds);
#else
	IReader *F					= FS.r_open	("$level$", "level.cform");
	R_ASSERT					(F);

	hdrCFORM					H;
	F->r						(&H,sizeof(hdrCFORM));
	Fvector*	verts			= (Fvector*)F->pointer();
	CDB::TRI*	tris			= (CDB::TRI*)(verts+H.vertcount);
	R_ASSERT					(CFORM_CURRENT_VERSION==H.version);
	Static.build				( verts, H.vertcount, tris, H.facecount, build_callback );

	m_BoundingVolume.set				(H.aabb);
#endif
#ifdef _XBOX
	g_SpatialSpace->initialize			(m_BoundingVolume);
	g_SpatialSpacePhysic->initialize	(m_BoundingVolume);
#else
	g_SpatialSpace->initialize			(H.aabb);
	g_SpatialSpacePhysic->initialize	(H.aabb);
#endif
	Sound->set_geometry_occ				( &Static );
	Sound->set_handler					( _sound_event );

#ifndef _XBOX
	FS.r_close					(F);
#endif
}
//----------------------------------------------------------------------
#ifdef DEBUG
void CObjectSpace::dbgRender()
{
	R_ASSERT(bDebug);

	RCache.set_Shader(sh_debug);
	for (u32 i=0; i<q_debug.boxes.size(); i++)
	{
		Fobb&		obb		= q_debug.boxes[i];
		Fmatrix		X,S,R;
		obb.xform_get(X);
		RCache.dbg_DrawOBB(X,obb.m_halfsize,D3DCOLOR_XRGB(255,0,0));
		S.scale		(obb.m_halfsize);
		R.mul		(X,S);
		RCache.dbg_DrawEllipse(R,D3DCOLOR_XRGB(0,0,255));
	}
	q_debug.boxes.clear();

	for (i=0; i<dbg_S.size(); i++)
	{
		std::pair<Fsphere,u32>& P = dbg_S[i];
		Fsphere&	S = P.first;
		Fmatrix		M;
		M.scale		(S.R,S.R,S.R);
		M.translate_over(S.P);
		RCache.dbg_DrawEllipse(M,P.second);
	}
	dbg_S.clear();
}
#endif
