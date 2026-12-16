#ifdef _XBOX
#include "../../../port/xray-x360/xr_3da/stdafx.h"
#else
#include "stdafx.h"
#endif
#pragma once

#ifdef _XBOX
#include "../../../port/xray-x360/xr_3da/Rain.h"
#include "../../../port/xray-x360/xr_3da/IGame_Persistent.h"
#include "../../../port/xray-x360/xr_3da/Environment.h"
#include "../../../port/xray-x360/xr_3da/rain_observer_xbox.h"
namespace { xr_rain_callback_xbox rain_observer_xbox=NULL;
xr_rain_metrics_callback_xbox rain_metrics_observer_xbox=NULL;
xr_rain_metrics_xbox rain_metrics_xbox;bool rain_metrics_active_xbox=false;
struct RainObservationScopeXbox {
    explicit RainObservationScopeXbox(u32 items){if(rain_metrics_observer_xbox){ZeroMemory(&rain_metrics_xbox,sizeof(rain_metrics_xbox));rain_metrics_active_xbox=true;}if(rain_observer_xbox)rain_observer_xbox("enter",items);}
    ~RainObservationScopeXbox(){rain_metrics_active_xbox=false;if(rain_metrics_observer_xbox)rain_metrics_observer_xbox("exit",rain_metrics_xbox);if(rain_observer_xbox)rain_observer_xbox("exit",0);}
}; }
void xr_rain_set_metrics_observer_xbox(xr_rain_metrics_callback_xbox callback)
{
    R_ASSERT2(!rain_metrics_active_xbox && (!rain_metrics_observer_xbox || !callback || callback==rain_metrics_observer_xbox),"Only one inactive native rain metrics observer may be changed");
    rain_metrics_observer_xbox=callback;
}
void xr_rain_set_observer_xbox(xr_rain_callback_xbox callback)
{
    R_ASSERT2(!rain_observer_xbox || !callback || callback==rain_observer_xbox,"Only one native rain observer may be registered");
    rain_observer_xbox=callback;
}
#else
#include "Rain.h"
#include "igame_persistent.h"
#include "environment.h"
#endif

#ifdef _XBOX
#ifdef _EDITOR
    #include "ui_toolscustom.h"
#else
    #include "../../../port/xray-x360/xr_3da/Render.h"
	#include "../../../port/xray-x360/xr_3da/IGame_Level.h"
	#include "../../../port/xray-x360/xr_3da/xr_area.h"
	#include "../../../port/xray-x360/xr_3da/xr_object.h"
#endif
#else
#ifdef _EDITOR
    #include "ui_toolscustom.h"
#else
    #include "render.h"
	#include "igame_level.h"
	#include "xr_area.h"
	#include "xr_object.h"
#endif
#endif

#ifdef _XBOX
#include "../../../port/xray-x360/xrCDB/rain_ray_options_xbox.h"
#include "../../../port/xray-x360/xr_3da/rain_collision_xbox.h"

#include "../../../port/xray-x360/xr_3da/ISpatial.h"
#include "../../../port/xray-x360/xr_3da/rain_collision_radius_xbox.h"
static float rain_dynamic_radius=0.f;
static float rain_width_scale=1.f;
extern "C" void xr_player_set_rain_presentation(float radius,float width)
{
    rain_dynamic_radius=radius;
    rain_width_scale=width;
}

namespace xr_rain_collision_xbox
{
    // Rain is simulated on the render thread. The collider owns only its
    // result buffer. Geometry belongs to the currently supplied level.
    static CDB::COLLIDER static_query;
#include "../xbox360/runtime/spatial/rain-segment-empty.inc"

    void reset()
    {
        static_query.r_free();
        release_rain_box();
    }

    BOOL pick(CObjectSpace& space, const Fvector& origin, const Fvector& direction,
              float& range, CObject* ignore)
    {
        static_query.ray_options(CDB::OPT_ONLYNEAREST | CDB::OPT_CULL | CDB::rain_ray_xbox);
        static_query.ray_query(space.GetStaticModel(),origin,direction,range);
        float nearest=range;
        if (static_query.r_count())
            nearest=_min(nearest,static_query.r_begin()->range);

        collide::rq_result dynamic_hit;
        if (xr_rain_dynamic_relevant(Device.vCameraPosition,origin,direction,nearest,rain_dynamic_radius) &&
            !rain_segment_empty(origin,direction,nearest) &&
            space.RayPick(origin,direction,nearest,collide::rqtObject,dynamic_hit,ignore))
            nearest=dynamic_hit.range;
        if (nearest>=range)
            return FALSE;
        range=nearest;
        return TRUE;
    }
}
#endif


#ifdef _XBOX
static int max_desired_items=2500;
extern "C" void xr_player_set_rain_limit(unsigned n) { max_desired_items=int(n); }
#else
static const int	max_desired_items	= 2500;
#endif
static const float	source_radius		= 12.5f;
static const float	source_offset		= 40.f;
static const float	max_distance		= source_offset*1.25f;
static const float	sink_offset			= -(max_distance-source_offset);
static const float	drop_length			= 5.f;
static const float	drop_width			= 0.30f;
static const float	drop_angle			= 3.0f;
static const float	drop_max_angle		= deg2rad(10.f);
static const float	drop_max_wind_vel	= 20.0f;
static const float	drop_speed_min		= 40.f;
static const float	drop_speed_max		= 80.f;

const int	max_particles		= 1000;
const int	particles_cache		= 400;
const float particles_time		= .3f;
 
//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CEffect_Rain::CEffect_Rain()
{
	state							= stIdle;
	
	snd_Ambient.create				("ambient\\rain",st_Effect,sg_Undefined);

	IReader*	F					= FS.r_open("$game_meshes$","dm\\rain.dm"); 
	VERIFY3							(F,"Can't open file.","dm\\rain.dm");
	DM_Drop							= ::Render->model_CreateDM		(F);

	//
	SH_Rain.create					("effects\\rain","fx\\fx_rain");
	hGeom_Rain.create				(FVF::F_LIT, RCache.Vertex.Buffer(), RCache.QuadIB);
	hGeom_Drops.create				(D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1, RCache.Vertex.Buffer(), RCache.Index.Buffer());
	p_create						();
	FS.r_close						(F);
}

CEffect_Rain::~CEffect_Rain()
{
#ifdef _XBOX
    xr_rain_collision_xbox::reset();
#endif
	snd_Ambient.destroy				();

	// Cleanup
	p_destroy						();
	::Render->model_Delete			(DM_Drop);
}

// Born
void	CEffect_Rain::Born		(Item& dest, float radius)
{
#ifdef _XBOX // optional rain ray metrics
    if(rain_metrics_active_xbox)++rain_metrics_xbox.born_calls;
#endif
	Fvector		axis;	
    axis.set			(0,-1,0);
	float gust			= g_pGamePersistent->Environment().wind_strength_factor/10.f;
	float k				= g_pGamePersistent->Environment().CurrentEnv.wind_velocity*gust/drop_max_wind_vel;
	clamp				(k,0.f,1.f);
	float	pitch		= drop_max_angle*k-PI_DIV_2;
    axis.setHP			(g_pGamePersistent->Environment().CurrentEnv.wind_direction,pitch);
    
	Fvector&	view	= Device.vCameraPosition;
	float		angle	= ::Random.randF	(0,PI_MUL_2);
	float		dist	= ::Random.randF	(); dist = _sqrt(dist)*radius; 
	float		x		= dist*_cos		(angle);
	float		z		= dist*_sin		(angle);
	dest.D.random_dir	(axis,deg2rad(drop_angle));
	dest.P.set			(x+view.x-dest.D.x*source_offset,source_offset+view.y,z+view.z-dest.D.z*source_offset);
//	dest.P.set			(x+view.x,height+view.y,z+view.z);
	dest.fSpeed			= ::Random.randF	(drop_speed_min,drop_speed_max);

	float height		= max_distance;
	RenewItem			(dest,height,RayPick(dest.P,dest.D,height,collide::rqtBoth));
}

BOOL CEffect_Rain::RayPick(const Fvector& s, const Fvector& d, float& range, collide::rq_target tgt)
{
#ifdef _XBOX // optional rain ray metrics
    LARGE_INTEGER rain_ray_started;const bool rain_measure=rain_metrics_active_xbox;
    if(rain_measure)QueryPerformanceCounter(&rain_ray_started);
#endif
	BOOL bRes 			= TRUE;
#ifdef _EDITOR
    Tools->RayPick		(s,d,range);
#else
#ifdef _XBOX
	R_ASSERT(tgt == collide::rqtBoth);
	bRes = xr_rain_collision_xbox::pick(g_pGameLevel->ObjectSpace,s,d,range,g_pGameLevel->CurrentViewEntity());
#else
	collide::rq_result	RQ;
	CObject* E 			= g_pGameLevel->CurrentViewEntity();
	bRes 				= g_pGameLevel->ObjectSpace.RayPick( s,d,range,tgt,RQ,E);	
    if (bRes) range 	= RQ.range;
#endif
#endif
#ifdef _XBOX // optional rain ray metrics
    if(rain_measure){
        LARGE_INTEGER ended;QueryPerformanceCounter(&ended);const u64 elapsed=u64(ended.QuadPart)-u64(rain_ray_started.QuadPart);
        ++rain_metrics_xbox.ray_calls;
        if(ended.QuadPart<rain_ray_started.QuadPart || elapsed>u64(-1)-rain_metrics_xbox.ray_ticks)++rain_metrics_xbox.errors;
        else rain_metrics_xbox.ray_ticks+=elapsed;
    }
#endif
    return bRes;
}

void CEffect_Rain::RenewItem(Item& dest, float height, BOOL bHit)
{
	dest.uv_set			= Random.randI(2);
    if (bHit){
		dest.dwTime_Life= Device.dwTimeGlobal + iFloor(1000.f*height/dest.fSpeed) - Device.dwTimeDelta;
		dest.dwTime_Hit	= Device.dwTimeGlobal + iFloor(1000.f*height/dest.fSpeed) - Device.dwTimeDelta;
		dest.Phit.mad	(dest.P,dest.D,height);
	}else{
		dest.dwTime_Life= Device.dwTimeGlobal + iFloor(1000.f*height/dest.fSpeed) - Device.dwTimeDelta;
		dest.dwTime_Hit	= Device.dwTimeGlobal + iFloor(2*1000.f*height/dest.fSpeed)-Device.dwTimeDelta;
		dest.Phit.set	(dest.P);
	}
}

void	CEffect_Rain::OnFrame	()
{
#ifndef _EDITOR
	if (!g_pGameLevel)			return;
#endif
	// Parse states
	float	factor				= g_pGamePersistent->Environment().CurrentEnv.rain_density;
	float	hemi_factor			= 1.f;
#ifndef _EDITOR
	CObject* E 					= g_pGameLevel->CurrentViewEntity();
	if (E&&E->renderable_ROS())
		hemi_factor				= 1.f-2.0f*(0.3f-_min(_min(1.f,E->renderable_ROS()->get_luminocity_hemi()),0.3f));
#endif

	switch (state)
	{
	case stIdle:		
		if (factor<EPS_L)		return;
		state					= stWorking;
		snd_Ambient.play		(0,sm_Looped);
		snd_Ambient.set_range	(source_offset,source_offset*2.f);
	break;
	case stWorking:
		if (factor<EPS_L){
			state				= stIdle;
			snd_Ambient.stop	();
			return;
		}
		break;
	}

	// ambient sound
	if (snd_Ambient._feedback()){
		Fvector					sndP;
		sndP.mad				(Device.vCameraPosition,Fvector().set(0,1,0),source_offset);
		snd_Ambient.set_position(sndP);
		snd_Ambient.set_volume	(1.1f*factor*hemi_factor);
	}
}

//#include "xr_input.h"
void	CEffect_Rain::Render	()
{
#ifdef _XBOX // optional rain observation
    RainObservationScopeXbox rain_scope(u32(items.size()));
#endif
#ifndef _EDITOR
	if (!g_pGameLevel)			return;
#endif
	float	factor				= g_pGamePersistent->Environment().CurrentEnv.rain_density;
	if (factor<EPS_L)			return;
#ifdef _XBOX // optional rain observation
    if(rain_observer_xbox)rain_observer_xbox("active",u32(items.size()));
#endif

	u32 desired_items			= iFloor	(0.5f*(1.f+factor)*float(max_desired_items));
	// visual
	float		factor_visual	= factor/2.f+.5f;
	Fvector3	f_rain_color	= g_pGamePersistent->Environment().CurrentEnv.rain_color;
	u32			u_rain_color	= color_rgba_f(f_rain_color.x,f_rain_color.y,f_rain_color.z,factor_visual);

	// born _new_ if needed
	float	b_radius_wrap_sqr	= _sqr((source_radius+.5f));
#ifdef _XBOX
    // The vertex stream below reserves four vertices per currently desired drop.
    if (items.size() > desired_items)
        items.resize(desired_items);
#endif
	if (items.size()<desired_items)	{
		// items.reserve		(desired_items);
		while (items.size()<desired_items)	{
			Item				one;
			Born				(one,source_radius);
			items.push_back		(one);
		}
	}

	// build source plane
#ifdef _XBOX // optional rain observation
    if(rain_metrics_active_xbox)rain_metrics_observer_xbox("populated",rain_metrics_xbox);
    if(rain_observer_xbox)rain_observer_xbox("populated",u32(items.size()));
#endif
    Fplane src_plane;
    Fvector norm	={0.f,-1.f,0.f};
    Fvector upper; 	upper.set(Device.vCameraPosition.x,Device.vCameraPosition.y+source_offset,Device.vCameraPosition.z);
    src_plane.build(upper,norm);
	
	// perform update
	u32			vOffset;
	FVF::LIT	*verts		= (FVF::LIT	*) RCache.Vertex.Lock(desired_items*4,hGeom_Rain->vb_stride,vOffset);
	FVF::LIT	*start		= verts;
#ifdef _XBOX // optional rain observation
    if(rain_observer_xbox)rain_observer_xbox("locked",u32(items.size()));
#endif
	const Fvector&	vEye	= Device.vCameraPosition;
	for (u32 I=0; I<items.size(); I++){
		// physics and time control
		Item&	one		=	items[I];

		if (one.dwTime_Hit<Device.dwTimeGlobal)		Hit (one.Phit);
		if (one.dwTime_Life<Device.dwTimeGlobal)	Born(one,source_radius);

// последн€€ дельта ??
//.		float xdt		= float(one.dwTime_Hit-Device.dwTimeGlobal)/1000.f;
//.		float dt		= Device.fTimeDelta;//xdt<Device.fTimeDelta?xdt:Device.fTimeDelta;
		float dt		= Device.fTimeDelta;
		one.P.mad		(one.D,one.fSpeed*dt);

		Device.Statistic->TEST1.Begin();
		Fvector	wdir;	wdir.set(one.P.x-vEye.x,0,one.P.z-vEye.z);
		float	wlen	= wdir.square_magnitude();
		if (wlen>b_radius_wrap_sqr)	{
			wlen		= _sqrt(wlen);
//.			Device.Statistic->TEST3.Begin();
			if ((one.P.y-vEye.y)<sink_offset){
				// need born
				one.invalidate();
			}else{
				Fvector		inv_dir, src_p;
				inv_dir.invert(one.D);
				wdir.div	(wlen);
				one.P.mad	(one.P, wdir, -(wlen+source_radius));
				if (src_plane.intersectRayPoint(one.P,inv_dir,src_p)){
					float dist_sqr	= one.P.distance_to_sqr(src_p);
					float height	= max_distance;
					if (RayPick(src_p,one.D,height,collide::rqtBoth)){	
						if (_sqr(height)<=dist_sqr){ 
							one.invalidate	();								// need born
//							Log("1");
						}else{	
							RenewItem	(one,height-_sqrt(dist_sqr),TRUE);		// fly to point
//							Log("2",height-dist);
						}
					}else{
						RenewItem		(one,max_distance-_sqrt(dist_sqr),FALSE);		// fly ...
//						Log("3",1.5f*b_height-dist);
					}
				}else{
					// need born
					one.invalidate();
//					Log("4");
				}
			}
//.			Device.Statistic->TEST3.End();
		}
		Device.Statistic->TEST1.End();

		// Build line
		Fvector&	pos_head	= one.P;
		Fvector		pos_trail;	pos_trail.mad	(pos_head,one.D,-drop_length*factor_visual);
		
		// Culling
		Fvector sC,lineD;	float sR; 
		sC.sub			(pos_head,pos_trail);
		lineD.normalize	(sC);
		sC.mul			(.5f);
		sR				= sC.magnitude();
		sC.add			(pos_trail);
		if (!::Render->ViewBase.testSphere_dirty(sC,sR))	continue;
		
		static Fvector2 UV[2][4]={
			{{0,1},{0,0},{1,1},{1,0}},
			{{1,0},{1,1},{0,0},{0,1}}
		};

		// Everything OK - build vertices
		Fvector	P,lineTop,camDir;
		camDir.sub			(sC,vEye);
		camDir.normalize	();
		lineTop.crossproduct(camDir,lineD);
#ifdef _XBOX
		float w = drop_width*rain_width_scale;
#else
		float w = drop_width;
#endif
		u32 s	= one.uv_set;
		P.mad(pos_trail,lineTop,-w);	verts->set(P,u_rain_color,UV[s][0].x,UV[s][0].y);	verts++;
		P.mad(pos_trail,lineTop,w);		verts->set(P,u_rain_color,UV[s][1].x,UV[s][1].y);	verts++;
		P.mad(pos_head, lineTop,-w);	verts->set(P,u_rain_color,UV[s][2].x,UV[s][2].y);	verts++;
		P.mad(pos_head, lineTop,w);		verts->set(P,u_rain_color,UV[s][3].x,UV[s][3].y);	verts++;
	}
	u32 vCount					= (u32)(verts-start);
#ifdef _XBOX // optional rain observation
    if(rain_observer_xbox)rain_observer_xbox("updated",u32(items.size()));
#endif
	RCache.Vertex.Unlock		(vCount,hGeom_Rain->vb_stride);
	
	// Render if needed
	if (vCount)	{
		HW.pDevice->SetRenderState	(D3DRS_CULLMODE,D3DCULL_NONE);
		RCache.set_xform_world		(Fidentity);
		RCache.set_Shader			(SH_Rain);
		RCache.set_Geometry			(hGeom_Rain);
		RCache.Render				(D3DPT_TRIANGLELIST,vOffset,0,vCount,0,vCount/2);
		HW.pDevice->SetRenderState	(D3DRS_CULLMODE,D3DCULL_CCW);
	}
	
	// Particles
#ifdef _XBOX // optional rain observation
    if(rain_observer_xbox)rain_observer_xbox("drawn",u32(items.size()));
#endif
	Particle*	P		= particle_active;
	if (0==P)			return;
	
	{
		float	dt				= Device.fTimeDelta;
		_IndexStream& _IS		= RCache.Index;
		RCache.set_Shader		(DM_Drop->shader);
		
		Fmatrix					mXform,mScale;
		int						pcount  = 0;
		u32						v_offset,i_offset;
		u32						vCount_Lock		= particles_cache*DM_Drop->number_vertices;
		u32						iCount_Lock		= particles_cache*DM_Drop->number_indices;
		IRender_DetailModel::fvfVertexOut* v_ptr= (IRender_DetailModel::fvfVertexOut*) RCache.Vertex.Lock	(vCount_Lock, hGeom_Drops->vb_stride, v_offset);
		u16*					i_ptr			= _IS.Lock													(iCount_Lock, i_offset);
		while (P)	{
			Particle*	next	=	P->next;
			
			// Update
			// P can be zero sometimes and it crashes
			P->time				-=	dt;
			if (P->time<0)	{
				p_free			(P);
				P				=	next;
				continue;
			}

			// Render
			if (::Render->ViewBase.testSphere_dirty(P->bounds.P, P->bounds.R))
			{
				// Build matrix
				float scale			=	P->time / particles_time;
				mScale.scale		(scale,scale,scale);
				mXform.mul_43		(P->mXForm,mScale);
				
				// XForm verts
				DM_Drop->transfer	(mXform,v_ptr,u_rain_color,i_ptr,pcount*DM_Drop->number_vertices);
				v_ptr			+=	DM_Drop->number_vertices;
				i_ptr			+=	DM_Drop->number_indices;
				pcount			++;

				if (pcount >= particles_cache) {
					// flush
					u32	dwNumPrimitives		= iCount_Lock/3;
					RCache.Vertex.Unlock	(vCount_Lock,hGeom_Drops->vb_stride);
					_IS.Unlock				(iCount_Lock);
					RCache.set_Geometry		(hGeom_Drops);
					RCache.Render			(D3DPT_TRIANGLELIST,v_offset, 0,vCount_Lock,i_offset,dwNumPrimitives);
					
					v_ptr					= (IRender_DetailModel::fvfVertexOut*)			RCache.Vertex.Lock	(vCount_Lock, hGeom_Drops->vb_stride, v_offset);
					i_ptr					= _IS.Lock										(iCount_Lock, i_offset);
					
					pcount	= 0;
				}
			}
			
			P = next;
		}

		// Flush if needed
		vCount_Lock						= pcount*DM_Drop->number_vertices;
		iCount_Lock						= pcount*DM_Drop->number_indices;
		u32	dwNumPrimitives				= iCount_Lock/3;
		RCache.Vertex.Unlock			(vCount_Lock,hGeom_Drops->vb_stride);
		_IS.Unlock						(iCount_Lock);
		if (pcount)	{
			RCache.set_Geometry		(hGeom_Drops);
			RCache.Render			(D3DPT_TRIANGLELIST,v_offset,0,vCount_Lock,i_offset,dwNumPrimitives);
		}
	}
}

// startup _new_ particle system
void	CEffect_Rain::Hit		(Fvector& pos)
{
#ifdef _XBOX // optional rain ray metrics
    if(rain_metrics_active_xbox)++rain_metrics_xbox.hit_attempts;
#endif
	if (0!=::Random.randI(2))	return;
	Particle*	P	= p_allocate();
	if (0==P)	return;

	P->time						= particles_time;
	P->mXForm.rotateY			(::Random.randF(PI_MUL_2));
	P->mXForm.translate_over	(pos);
	P->mXForm.transform_tiny	(P->bounds.P,DM_Drop->bv_sphere.P);
	P->bounds.R					= DM_Drop->bv_sphere.R;
}

// initialize particles pool
void CEffect_Rain::p_create		()
{
	// pool
	particle_pool.resize	(max_particles);
	for (u32 it=0; it<particle_pool.size(); it++)
	{
		Particle&	P	= particle_pool[it];
		P.prev			= it?(&particle_pool[it-1]):0;
		P.next			= (it<(particle_pool.size()-1))?(&particle_pool[it+1]):0;
	}
	
	// active and idle lists
	particle_active	= 0;
	particle_idle	= &particle_pool.front();
}

// destroy particles pool
void CEffect_Rain::p_destroy	()
{
	// active and idle lists
	particle_active	= 0;
	particle_idle	= 0;
	
	// pool
	particle_pool.clear	();
}

// _delete_ node from _list_
void CEffect_Rain::p_remove	(Particle* P, Particle* &LST)
{
	VERIFY		(P);
	Particle*	prev		= P->prev;	P->prev = NULL;
	Particle*	next		= P->next;	P->next	= NULL;
	if (prev) prev->next	= next;
	if (next) next->prev	= prev;
	if (LST==P)	LST			= next;
}

// insert node at the top of the head
void CEffect_Rain::p_insert	(Particle* P, Particle* &LST)
{
	VERIFY		(P);
	P->prev					= 0;
	P->next					= LST;
	if (LST)	LST->prev	= P;
	LST						= P;
}

// determine size of _list_
int CEffect_Rain::p_size	(Particle* P)
{
	if (0==P)	return 0;
	int cnt = 0;
	while (P)	{
		P	=	P->next;
		cnt +=	1;
	}
	return cnt;
}

// alloc node
CEffect_Rain::Particle*	CEffect_Rain::p_allocate	()
{
	Particle*	P			= particle_idle;
	if (0==P)				return NULL;
	p_remove	(P,particle_idle);
	p_insert	(P,particle_active);
	return		P;
}

// xr_free node
void	CEffect_Rain::p_free(Particle* P)
{
	p_remove	(P,particle_active);
	p_insert	(P,particle_idle);
}
