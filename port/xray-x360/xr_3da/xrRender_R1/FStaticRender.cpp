// CRender.cpp: implementation of the CRender class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "cell_dynamic_visibility_xbox.h"
#endif
#ifdef _XBOX
#include "../../xbox360/runtime/render/render_pass.h"
#include "../../xbox360/runtime/render/r1_display_fog_xbox.h"
extern "C" void xr_cordon_spatial_render_frame();
namespace cordon_dynamic_profile {
enum Stage { Query, Sort, Hud, ActorLight, Sector, Occlusion, ObjectLight, Queue, GlowOrLight, Count };
static u64 elapsed[Count], candidates, submissions;
static bool time_unchanged_sectors=false;
static u64 timed_sectors;
class Scope {
    Stage stage;
    LARGE_INTEGER start;
public:
    explicit Scope(Stage value) : stage(value) { QueryPerformanceCounter(&start); }
    ~Scope() {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        elapsed[stage] += now.QuadPart - start.QuadPart;
    }
};
}
extern "C" void xr_cordon_dynamic_profile(u64* out) {
    using namespace cordon_dynamic_profile;
    CopyMemory(out, elapsed, sizeof(elapsed));
    out[Count] = candidates;
    out[Count+1] = submissions;
}
extern "C" void xr_cordon_profile_unchanged_sectors(bool value) {
    cordon_dynamic_profile::time_unchanged_sectors=value;
}
extern "C" u64 xr_cordon_profile_sector_samples() { return cordon_dynamic_profile::timed_sectors; }
#define XR_CORDON_MEASURE(stage, statement) do { \
    cordon_dynamic_profile::Scope timer(cordon_dynamic_profile::stage); \
    statement; \
} while (false)
#define XR_R1_PASS(x) render_pass_clock::enter(render_pass_clock::x)
#endif
#ifdef _XBOX
#include "level_graph_storage_xbox.h"
#endif
#ifdef _XBOX
#include "r1_rt_native_xbox.h"
#endif
#include "..\igame_persistent.h"
#include "..\environment.h"
#include "..\fbasicvisual.h"
#include "..\CustomHUD.h"
#include "..\xr_object.h"
#include "..\fmesh.h"
#include "..\SkeletonCustom.h"
#include "..\xrRender\lighttrack.h"
#ifdef _XBOX
#include "r1_shader_compile_xbox.h"
#include "../../xbox360/runtime/render/r1-queue-breakdown.h"
#include "../../xbox360/runtime/render/r1-batch-lookup.h"

namespace r1_queue_breakdown {
    static bool active;
    static u64 totals[Fields];
    static Peak peak;

    static u64 now()
    {
        LARGE_INTEGER tick;
        QueryPerformanceCounter(&tick);
        return tick.QuadPart;
    }

    static void add(u64 bind, u64 submit, u64 clear, ISpatial* spatial, u32 type)
    {
        totals[Bind] += bind;
        totals[Submit] += submit;
        totals[Clear] += clear;
        ++totals[Calls];
        if (bind+submit+clear <= peak.ticks[Bind]+peak.ticks[Submit]+peak.ticks[Clear])
            return;
        peak.ticks[Bind] = bind;
        peak.ticks[Submit] = submit;
        peak.ticks[Clear] = clear;
        peak.frame = Device.dwFrame;
        peak.visual_type = type;
        const CObject* object = spatial->dcast_CObject();
        peak.object_id = object ? object->ID() : u32(-1);
        const shared_str name = object ? object->cName() : shared_str();
        strncpy_s(peak.name,sizeof(peak.name),*name ? *name : "-",_TRUNCATE);
    }

    extern "C" void xr_r1_queue_measure(bool enabled)
    {
        active = enabled;
        if (enabled) {
            ZeroMemory(totals,sizeof(totals));
            ZeroMemory(&peak,sizeof(peak));
        }
    }

    extern "C" void xr_r1_queue_snapshot(u64 (&out)[Fields])
    {
        CopyMemory(out,totals,sizeof(totals));
    }

    extern "C" void xr_r1_queue_peak(Peak* out)
    {
        *out = peak;
    }
}

#include "../../xbox360/runtime/spatial/spatial_level_profile.h"
#include "cell_geometry_binding_xbox.h"
#include "../../../../port/xray-x360/xr_3da/xcel_camera_xbox.h"

#include "../IGame_Level.h"
extern "C" bool cordon_native_model_inputs();
#include "r1_render_stage_observer_xbox.h"
#include "r1_post_static_observer_xbox.h"
#include "r1_late_stage_observer_xbox.h"
#include "r1_render_clear_observer_xbox.h"
#include "../../xrCore/xr_lifetime_storage_xbox.h"
extern void xr_stripify_scratch_release_xbox();
extern void xr_r1_release_tree_constants_xbox();
#endif
 
using	namespace		R_dsgraph;
#ifdef _XBOX
namespace { u64 detail_lod_ticks; }
extern "C" u64 xr_r1_detail_lod_ticks() { return detail_lod_ticks; }
extern "C" void xr_r1_hom_view_scope(bool active);
extern "C" void xr_r1_static_hom_scope(bool active);
namespace {
    class ActiveHomView {
    public:
        ActiveHomView()
        {
            xr_r1_hom_view_scope(true);
            r1_batch_lookup::xr_r1_batch_scope(true);
        }
        ~ActiveHomView()
        {
            r1_batch_lookup::xr_r1_batch_scope(false);
            xr_r1_hom_view_scope(false);
        }
    };
}


void xr_spatial_fog_range(float& near_distance, float& far_distance)
{
    if (xr_cell_geometry_xbox.diagnostic) {
        near_distance = 10000.f;
        far_distance = 11000.f;
        return;
    }
    if (xr_cell_geometry_xbox.update) {
        far_distance = xr_cell_geometry_xbox.fog_end;
        near_distance = far_distance - xr_cell_geometry_xbox.fog_fade;
        return;
    }
    const SpatialLevelProfile* profile = xr_spatial_level_profile();
    if (!profile) {
        const float scale = r1_display_fog_scale_xbox();
        near_distance *= scale;
        far_distance *= scale;
        return;
    }

    // The catalog works in XZ around the actor. Bound every ray in the view
    // frustum to the inner radius, including corners and third-person offset.
    static u32 frame = u32(-1);
    static float max_depth;
    if (frame != Device.dwFrame) {
        frame = Device.dwFrame;
        const float x = 1.f / _max(_abs(Device.mProject._11), .1f);
        const float y = 1.f / _max(_abs(Device.mProject._22), .1f);
        float offset = 0.f;
        if (g_pGameLevel && g_pGameLevel->CurrentEntity()) {
            const Fvector& actor = g_pGameLevel->CurrentEntity()->Position();
            offset = _sqrt(_sqr(actor.x - Device.vCameraPosition.x) +
                           _sqr(actor.z - Device.vCameraPosition.z));
        }
        max_depth = (profile->inner - profile->refresh - offset - 4.f) / _sqrt(1.f + x*x + y*y);
    }
    far_distance = _max(2.f, _min(far_distance * profile->scale, max_depth));
    near_distance = _max(.02f, _min(near_distance * profile->scale, far_distance - profile->fade));
}
#endif

CRender													RImplementation;
#ifdef _XBOX
namespace { xr_r1_render_stage_callback_xbox render_stage_observer_xbox=NULL; }
namespace { xr_r1_late_stage_callback_xbox late_stage_observer_xbox=NULL; }
void xr_r1_set_late_stage_observer_xbox(xr_r1_late_stage_callback_xbox callback)
{
    R_ASSERT2(!late_stage_observer_xbox || !callback || callback==late_stage_observer_xbox,"Only one native late-stage observer may be registered");
    late_stage_observer_xbox=callback;
}
namespace { xr_r1_post_static_callback_xbox post_static_observer_xbox=NULL; }
void xr_r1_set_post_static_observer_xbox(xr_r1_post_static_callback_xbox callback)
{
    R_ASSERT2(!post_static_observer_xbox || !callback || callback==post_static_observer_xbox,"Only one native post-static observer may be registered");
    post_static_observer_xbox=callback;
}
namespace { xr_r1_render_stage_callback_xbox render_clear_observer_xbox=NULL; }
void xr_r1_set_render_clear_observer_xbox(xr_r1_render_stage_callback_xbox callback)
{
    R_ASSERT2(!render_clear_observer_xbox || !callback || callback==render_clear_observer_xbox,"Only one native render-clear observer may be registered");
    render_clear_observer_xbox=callback;
}
void xr_r1_set_render_stage_observer_xbox(xr_r1_render_stage_callback_xbox callback)
{
    R_ASSERT2(!render_stage_observer_xbox || !callback || callback==render_stage_observer_xbox,"Only one native render-stage observer may be registered");
    render_stage_observer_xbox=callback;
}
#endif


//////////////////////////////////////////////////////////////////////////
ShaderElement*			CRender::rimp_select_sh_dynamic	(IRender_Visual	*pVisual, float cdist_sq)
{
	switch (phase)		{
	case PHASE_NORMAL:	return (RImplementation.L_Projector->shadowing()?pVisual->shader->E[SE_R1_NORMAL_HQ]:pVisual->shader->E[SE_R1_NORMAL_LQ])._get();
	case PHASE_POINT:	return pVisual->shader->E[SE_R1_LPOINT]._get();
	case PHASE_SPOT:	return pVisual->shader->E[SE_R1_LSPOT]._get();
	default:			NODEFAULT;
	}
#ifdef DEBUG
	return	0;
#endif
}
//////////////////////////////////////////////////////////////////////////
ShaderElement*			CRender::rimp_select_sh_static	(IRender_Visual	*pVisual, float cdist_sq)
{
	switch (phase)		{
	case PHASE_NORMAL:	return (((_sqrt(cdist_sq) - pVisual->vis.sphere.R)<44)?pVisual->shader->E[SE_R1_NORMAL_HQ]:pVisual->shader->E[SE_R1_NORMAL_LQ])._get();
	case PHASE_POINT:	return pVisual->shader->E[SE_R1_LPOINT]._get();
	case PHASE_SPOT:	return pVisual->shader->E[SE_R1_LSPOT]._get();
	default:			NODEFAULT;
	}
#ifdef DEBUG
	return	0;
#endif
}

//////////////////////////////////////////////////////////////////////////
void					CRender::create					()
{
	L_DB				= 0;
	L_Shadows			= 0;
	L_Projector			= 0;

	Device.seqFrame.Add	(this,REG_PRIORITY_HIGH+0x12345678);

	// c-setup
	::Device.Resources->RegisterConstantSetup("L_dynamic_pos",		&r1_dlight_binder_PR);
	::Device.Resources->RegisterConstantSetup("L_dynamic_color",	&r1_dlight_binder_color);
	::Device.Resources->RegisterConstantSetup("L_dynamic_xform",	&r1_dlight_binder_xform);

	// distortion
	u32		v_dev	= CAP_VERSION(HW.Caps.raster_major, HW.Caps.raster_minor);
	u32		v_need	= CAP_VERSION(1,4);
	if ( v_dev >= v_need )						o.distortion = TRUE;
	else										o.distortion = FALSE;
	if (strstr(Core.Params,"-nodistort"))		o.distortion = FALSE;
	Msg				("* distortion: %s, dev(%d),need(%d)",o.distortion?"used":"unavailable",v_dev,v_need);
	m_skinning					= -1;

	// disasm
	o.disasm					= (strstr(Core.Params,"-disasm"))?		TRUE	:FALSE	;
	o.forceskinw				= (strstr(Core.Params,"-skinw"))?		TRUE	:FALSE	;
	c_ldynamic_props			= "L_dynamic_props";

//---------
	Target						= xr_new<CRenderTarget>		();
//---------
	//
	Models						= xr_new<CModelPool>		();
	L_Dynamic					= xr_new<CLightR_Manager>	();
	PSLibrary.OnCreate			();
//.	HWOCC.occq_create			(occq_size);

	xrRender_apply_tf			();
	::PortalTraverser.initialize();
}

void					CRender::destroy				()
{
#ifdef _XBOX
    post_static_observer_xbox=NULL;
    xr_r1_rt_shutdown_xbox();
#endif
	::PortalTraverser.destroy	();
//.	HWOCC.occq_destroy			();
	PSLibrary.OnDestroy			();
	
	xr_delete					(L_Dynamic);
	xr_delete					(Models);
	
	//*** Components
	xr_delete					(Target);
	Device.seqFrame.Remove		(this);

#ifndef _XBOX
    r_dsgraph_destroy();
#else
    const u32 previous_graph_capacity=xr_release_level_graph_xbox(*this);
    Msg("XBOX_R1_DSGRAPH_RESTART maps=8 prior_capacity=%u after_capacity=0",previous_graph_capacity);
    Msg("XBOX_R1_SPATIAL_STORAGE renderables=%u renderables_capacity=%u spatial=%u spatial_capacity=%u",lstRenderables.size(),u32(lstRenderables.capacity()),lstSpatial.size(),u32(lstSpatial.capacity()));
    xr_release_storage_xbox(lstRenderables);xr_release_storage_xbox(lstSpatial);
    xr_stripify_scratch_release_xbox();
#endif
#ifdef _XBOX
    // Level owners are already destroyed; release only their empty storage.
    R_ASSERT2(!b_loaded,"Native renderer destroy retains a loaded level");
    xr_release_storage_xbox(Sectors);xr_release_storage_xbox(Portals);
    xr_release_storage_xbox(Visuals);xr_release_storage_xbox(SWIs);
    xr_release_storage_xbox(Shaders);xr_release_storage_xbox(DCL);
    xr_release_storage_xbox(VB);xr_release_storage_xbox(IB);
    Msg("XBOX_R1_QUERY_STORAGE owner=sector rows=%d",Sectors_xrc.r_count());
    Sectors_xrc.r_free();
    Msg("XBOX_R1_QUERY_STORAGE owner=global rows=%d",XRC.r_count());
    XRC.r_free();
    Msg("XBOX_R1_LEVEL_STORAGE_RELEASE containers=8 queries=2");
    c_ldynamic_props=NULL;
    xr_r1_release_tree_constants_xbox();
    Msg("XBOX_R1_CONSTANT_LIFETIME_CLEAR names=1");
#endif
}

void					CRender::reset_begin			()
{
	xr_delete					(Target);
//.	HWOCC.occq_destroy			();
}

void					CRender::reset_end				()
{
	xrRender_apply_tf			();
//.	HWOCC.occq_create			(occq_size);
	Target						=	xr_new<CRenderTarget>	();
	if (L_Projector)			L_Projector->invalidate		();
}

void					CRender::OnFrame				()
{
	Models->DeleteQueue	();
}

// Implementation
IRender_ObjectSpecific*	CRender::ros_create				(IRenderable* parent)					{ return xr_new<CROS_impl>();			}
void					CRender::ros_destroy			(IRender_ObjectSpecific* &p)			{ xr_delete(p);							}
IRender_Visual*			CRender::model_Create			(LPCSTR name, IReader* data)			{ return Models->Create(name,data);		}
IRender_Visual*			CRender::model_CreateChild		(LPCSTR name, IReader* data)			{ return Models->CreateChild(name,data);}
IRender_Visual*			CRender::model_Duplicate		(IRender_Visual* V)						{ return Models->Instance_Duplicate(V);	}
void					CRender::model_Delete			(IRender_Visual* &V, BOOL bDiscard)		{ Models->Delete(V,bDiscard);			}
IRender_DetailModel*	CRender::model_CreateDM			(IReader*F)
{
	CDetail*	D		= xr_new<CDetail> ();
	D->Load				(F);
	return D;
}
void					CRender::model_Delete			(IRender_DetailModel* & F)
{
	if (F)
	{
		CDetail*	D	= (CDetail*)F;
		D->Unload		();
		xr_delete		(D);
		F				= NULL;
	}
}
IRender_Visual*			CRender::model_CreatePE			(LPCSTR name)	
{ 
	PS::CPEDef*	SE		= PSLibrary.FindPED	(name);		R_ASSERT3(SE,"Particle effect doesn't exist",name);
	return				Models->CreatePE	(SE);
}

IRender_Visual*			CRender::model_CreateParticles	(LPCSTR name)	
{ 
	PS::CPEDef*	SE		= PSLibrary.FindPED	(name);
	if (SE) return		Models->CreatePE	(SE);
	else{
		PS::CPGDef*	SG	= PSLibrary.FindPGD	(name);		R_ASSERT3(SG,"Particle effect or group doesn't exist",name);
		return			Models->CreatePG	(SG);
	}
}
void					CRender::models_Prefetch		()					{ Models->Prefetch	();}
void					CRender::models_Clear			(BOOL b_complete)	{ Models->ClearPool	(b_complete);}

ref_shader				CRender::getShader				(int id)			{ VERIFY(id<int(Shaders.size()));	return Shaders[id];	}
IRender_Portal*			CRender::getPortal				(int id)			{ VERIFY(id<int(Portals.size()));	return Portals[id];	}
IRender_Sector*			CRender::getSector				(int id)			{ VERIFY(id<int(Sectors.size()));	return Sectors[id];	}
IRender_Sector*			CRender::getSectorActive		()					{ return pLastSector;									}
IRender_Visual*			CRender::getVisual				(int id)			{ VERIFY(id<int(Visuals.size()));	return Visuals[id];	}
D3DVERTEXELEMENT9*		CRender::getVB_Format			(int id)			{ VERIFY(id<int(DCL.size()));		return DCL[id].begin();	}
IDirect3DVertexBuffer9*	CRender::getVB					(int id)			{ VERIFY(id<int(VB.size()));		return VB[id];		}
IDirect3DIndexBuffer9*	CRender::getIB					(int id)			{ VERIFY(id<int(IB.size()));		return IB[id];		}
IRender_Target*			CRender::getTarget				()					{ return Target;										}
FSlideWindowItem*		CRender::getSWI					(int id)			{ VERIFY(id<int(SWIs.size()));		return &SWIs[id];	}

IRender_Light*			CRender::light_create			()					{ return L_DB->Create();								}

IRender_Glow*			CRender::glow_create			()					{ return xr_new<CGlow>();								}

void					CRender::flush					()					{ r_dsgraph_render_graph	(0);						}

BOOL					CRender::occ_visible			(vis_data& P)		{ return HOM.visible(P);								}
BOOL					CRender::occ_visible			(sPoly& P)			{ return HOM.visible(P);								}
BOOL					CRender::occ_visible			(Fbox& P)			{ return HOM.visible(P);								}
ENGINE_API	extern BOOL g_bRendering;
void					CRender::add_Visual				(IRender_Visual* V )
{
	VERIFY				(g_bRendering);
	add_leafs_Dynamic	(V);									
}
void					CRender::add_Geometry			(IRender_Visual* V ){ add_Static(V,View->getMask());						}
void					CRender::add_StaticWallmark		(ref_shader& S, const Fvector& P, float s, CDB::TRI* T, Fvector* verts)
{
	if (T->suppress_wm)	return;
	VERIFY2							(_valid(P) && _valid(s) && T && verts && (s>EPS_L), "Invalid static wallmark params");
	Wallmarks->AddStaticWallmark	(T,verts,P,&*S,s);
}

void					CRender::clear_static_wallmarks	()
{
	Wallmarks->clear				();
}

void					CRender::add_SkeletonWallmark	(intrusive_ptr<CSkeletonWallmark> wm)
{
	Wallmarks->AddSkeletonWallmark				(wm);
}
void					CRender::add_SkeletonWallmark	(const Fmatrix* xf, CKinematics* obj, ref_shader& sh, const Fvector& start, const Fvector& dir, float size)
{
	Wallmarks->AddSkeletonWallmark				(xf, obj, sh, start, dir, size);
}
void					CRender::add_Occluder			(Fbox2&	bb_screenspace	)
{
	VERIFY					(_valid(bb_screenspace));
	HOM.occlude				(bb_screenspace);
}

#include "../PS_instance.h"
void					CRender::set_Object				(IRenderable*		O )	
{
	VERIFY					(g_bRendering);
	val_pObject				= O;		// NULL is OK, trust me :)
	if (val_pObject)		{
		VERIFY(dynamic_cast<CObject*>(O)||dynamic_cast<CPS_Instance*>(O));
		if (O->renderable.pROS) { VERIFY(dynamic_cast<CROS_impl*>(O->renderable.pROS)); }
	}
	if (PHASE_NORMAL==phase)	{
		if (L_Shadows)
			L_Shadows->set_object	(O);
		
		if (L_Projector)
			L_Projector->set_object	(O);
	} else {
		if (L_Shadows)
			L_Shadows->set_object(0);

		if (L_Projector)
			L_Projector->set_object	(0);
	}
}
void					CRender::apply_object			(IRenderable*		O )
{
	if (0==O)			return	;
	if (PHASE_NORMAL==phase	&& O->renderable_ROS())		{
		CROS_impl& LT		= *((CROS_impl*)O->renderable.pROS);
		VERIFY(dynamic_cast<CObject*>(O)||dynamic_cast<CPS_Instance*>(O));
		VERIFY(dynamic_cast<CROS_impl*>(O->renderable.pROS));
		float o_hemi		= 0.5f*LT.get_hemi						();
		float o_sun			= 0.5f*LT.get_sun						();
		RCache.set_c		(c_ldynamic_props,o_sun,o_sun,o_sun,o_hemi);
		// shadowing
		if ((LT.shadow_recv_frame==Device.dwFrame) && O->renderable_ShadowReceive())	
			RImplementation.L_Projector->setup	(LT.shadow_recv_slot);
	}
}

// Misc
float					g_fSCREEN;
static	BOOL			gm_Nearer	= 0;

IC		void			gm_SetNearer		(BOOL bNearer)
{
	if (bNearer	!= gm_Nearer)
	{
		gm_Nearer	= bNearer;
		if (gm_Nearer)	RImplementation.rmNear	();
		else			RImplementation.rmNormal();
	}
}

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////
CRender::CRender	()
{
}

CRender::~CRender	()
{
}

extern float		r_ssaDISCARD;
extern float		r_ssaDONTSORT;
extern float		r_ssaLOD_A,			r_ssaLOD_B;
extern float		r_ssaGLOD_start,	r_ssaGLOD_end;
extern float		r_ssaHZBvsTEX;

ICF bool			pred_sp_sort		(ISpatial* _1, ISpatial* _2)
{
	float	d1		= _1->spatial.sphere.P.distance_to_sqr(Device.vCameraPosition);
	float	d2		= _2->spatial.sphere.P.distance_to_sqr(Device.vCameraPosition);
	return	d1<d2;
}

#ifdef _XBOX
namespace {
struct RenderableDistance {
    ISpatial* spatial;
    float squared_distance;

    bool operator<(const RenderableDistance& other) const {
        return squared_distance < other.squared_distance;
    }
};

__declspec(noinline) bool sort_renderables_by_distance(xr_vector<ISpatial*>& objects)
{
    static RenderableDistance entries[2048];
    if (objects.size() > _countof(entries)) return false;
    for (u32 i = 0; i < objects.size(); ++i) {
        ISpatial* object = objects[i];
        const float distance = object->spatial.sphere.P.distance_to_sqr(Device.vCameraPosition);
        if (!_valid(distance)) return false;
        entries[i].spatial = object;
        entries[i].squared_distance = distance;
    }
    std::sort(entries, entries + objects.size());
    for (u32 i = 0; i < objects.size(); ++i)
        objects[i] = entries[i].spatial;
    return true;
}
}
#endif
void CRender::Calculate				()
{
#ifdef _XBOX
	XR_R1_PASS(Hom);
	xr_cordon_spatial_render_frame();
#endif
	Device.Statistic->RenderCALC.Begin();

	// Transfer to global space to avoid deep pointer access
	IRender_Target* T				=	getTarget	();
	float	fov_factor				=	_sqr		(90.f / Device.fFOV);
	g_fSCREEN						=	float(T->get_width()*T->get_height())*fov_factor*(EPS_S+ps_r__LOD);
	r_ssaDISCARD					=	_sqr(ps_r__ssaDISCARD)		/g_fSCREEN;
	r_ssaDONTSORT					=	_sqr(ps_r__ssaDONTSORT/3)	/g_fSCREEN;
	r_ssaLOD_A						=	_sqr(ps_r1_ssaLOD_A/3)		/g_fSCREEN;
	r_ssaLOD_B						=	_sqr(ps_r1_ssaLOD_B/3)		/g_fSCREEN;
#ifdef _XBOX
    if (xr_cell_geometry_xbox.update) {
        // Use the original mesh leaves in place of large, multi-cell impostors.
        r_ssaLOD_A = r_ssaLOD_B = 0.f;
        if (g_pGameLevel && g_pGameLevel->CurrentEntity())
            xr_cell_geometry_xbox.update(xr_xcell_camera::center(Device.dwFrame, g_pGameLevel->CurrentEntity()->Position(), Device.vCameraPosition));
    }
#endif
	r_ssaGLOD_start					=	_sqr(ps_r__GLOD_ssa_start/3)/g_fSCREEN;
	r_ssaGLOD_end					=	_sqr(ps_r__GLOD_ssa_end/3)	/g_fSCREEN;
	r_ssaHZBvsTEX					=	_sqr(ps_r__ssaHZBvsTEX/3)	/g_fSCREEN;

#ifdef _XBOX
    Fmatrix* visibility_transform = &Device.mFullTransform;
    Fmatrix fog_transform;
    const float fog_scale = r1_display_fog_scale_xbox();
    // Cell coverage controls resident geometry. A camera-relative fog plane
    // would reject whole visuals or portals before the cell shader can fade them.
    if (!xr_cell_geometry_xbox.update && (xr_spatial_level_profile() || fog_scale < 1.0f))
    {
        const CEnvDescriptorMixer& environment = g_pGamePersistent->Environment().CurrentEnv;
        float fog_near = environment.fog_near;
        float fog_end = environment.fog_far;
        xr_spatial_fog_range(fog_near, fog_end);
        const float cutoff = fog_end + (xr_spatial_level_profile() ? 2.f : _max(3.0f, fog_end * 0.05f));
        const float z_near = -Device.mProject._43 / Device.mProject._33;
        if (cutoff > z_near + EPS_S && cutoff < environment.far_plane)
        {
            // Keep the current FOV and projection for actual drawing, the sky and HUD.
            // Only visibility and portal clipping use the closer far plane.
            Fmatrix projection = Device.mProject;
            projection._33 = cutoff / (cutoff - z_near);
            projection._43 = -projection._33 * z_near;
            fog_transform.mul(projection, Device.mView);
            visibility_transform = &fog_transform;
        }
    }
    // Frustum & HOM rendering
    ViewBase.CreateFromMatrix(*visibility_transform, FRUSTUM_P_LRTB | FRUSTUM_P_FAR);
#else
	// Frustum & HOM rendering
	ViewBase.CreateFromMatrix		(Device.mFullTransform,FRUSTUM_P_LRTB|FRUSTUM_P_FAR);
#endif
	View							= 0;
	HOM.Enable						();
	HOM.Render						(ViewBase);
	gm_SetNearer					(FALSE);
	phase							= PHASE_NORMAL;

#ifdef _XBOX
	XR_R1_PASS(Sector);
#endif
	// Detect camera-sector
	if (!vLastCameraPos.similar(Device.vCameraPosition,EPS_S)) 
	{
		CSector* pSector		= (CSector*)detectSector(Device.vCameraPosition);
		if (0==pSector) pSector = pLastSector;
		pLastSector				= pSector;
		vLastCameraPos.set		(Device.vCameraPosition);
	}

	// Check if camera is too near to some portal - if so force DualRender
	if (rmPortals) 
	{
		Fvector box_radius;		box_radius.set(EPS_L*2,EPS_L*2,EPS_L*2);
		Sectors_xrc.box_options	(CDB::OPT_FULL_TEST);
		Sectors_xrc.box_query	(rmPortals,Device.vCameraPosition,box_radius);
		for (int K=0; K<Sectors_xrc.r_count(); K++)
		{
			CPortal*	pPortal		= (CPortal*) Portals[rmPortals->get_tris()[Sectors_xrc.r_begin()[K].id].dummy];
			pPortal->bDualRender	= TRUE;
		}
	}
	//
	if (L_DB)
		L_DB->Update();

	// Main process
	marker	++;
	if (pLastSector)
	{
#ifdef _XBOX
		XR_R1_PASS(Portals);
	// Traverse sector/portal structure
#else
		// Traverse sector/portal structure
#endif
		PortalTraverser.traverse	
			(
			pLastSector,
			ViewBase,
			Device.vCameraPosition,
#ifdef _XBOX
			*visibility_transform,
#else
			Device.mFullTransform,
#endif
			CPortalTraverser::VQ_HOM + CPortalTraverser::VQ_SSA + CPortalTraverser::VQ_FADE
			);

#ifdef _XBOX
		XR_R1_PASS(StaticVisibility);
        xr_r1_static_hom_scope(true);
	// Determine visibility for static geometry hierrarhy
#else
		// Determine visibility for static geometry hierrarhy
#endif
		if  (psDeviceFlags.test(rsDrawStatic))	{
			for (u32 s_it=0; s_it<PortalTraverser.r_sectors.size(); s_it++)
			{
				CSector*	sector		= (CSector*)PortalTraverser.r_sectors[s_it];
				IRender_Visual*	root	= sector->root();
				for (u32 v_it=0; v_it<sector->r_frustums.size(); v_it++)
				{
					set_Frustum			(&(sector->r_frustums[v_it]));
					add_Geometry		(root);
				}
			}
		}

#ifdef _XBOX
        xr_r1_static_hom_scope(false);
		XR_R1_PASS(DynamicVisibility);
        const ActiveHomView ready_view;
	// Traverse object database
#else
		// Traverse object database
#endif
		if  (psDeviceFlags.test(rsDrawDynamic))	{
#ifdef _XBOX
			XR_CORDON_MEASURE(Query, g_SpatialSpace->q_frustum ( lstRenderables, ISpatial_DB::O_ORDERED, STYPE_RENDERABLE + STYPE_LIGHTSOURCE, ViewBase ));
			cordon_dynamic_profile::candidates += lstRenderables.size();
#else
			g_SpatialSpace->q_frustum
				(
				lstRenderables,
				ISpatial_DB::O_ORDERED,
				STYPE_RENDERABLE + STYPE_LIGHTSOURCE,
				ViewBase
				);
#endif

			// Exact sorting order (front-to-back)
#ifdef _XBOX
            XR_CORDON_MEASURE(Sort, {
                if (lstRenderables.size() > 1 && !sort_renderables_by_distance(lstRenderables))
                    std::sort(lstRenderables.begin(),lstRenderables.end(),pred_sp_sort);
            });
#else
			std::sort							(lstRenderables.begin(),lstRenderables.end(),pred_sp_sort);
#endif

			// Determine visibility for dynamic part of scene
#ifdef _XBOX
			XR_CORDON_MEASURE(Hud, {
			set_Object							(0);
			g_pGameLevel->pHUD->Render_First	( );	// R1 shadows
			g_pGameLevel->pHUD->Render_Last		( );	
			});
#else
			set_Object							(0);
			g_pGameLevel->pHUD->Render_First	( );	// R1 shadows
			g_pGameLevel->pHUD->Render_Last		( );	
#endif
			u32 uID_LTRACK						= 0xffffffff;
			if (phase==PHASE_NORMAL)			{
				uLastLTRACK	++;
				if (lstRenderables.size())		uID_LTRACK	= uLastLTRACK%lstRenderables.size();

				// update light-vis for current entity / actor
				CObject*	O					= g_pGameLevel->CurrentViewEntity();
				if (O)		{
					CROS_impl*	R					= (CROS_impl*) O->ROS();
#ifdef _XBOX
					if (R) XR_CORDON_MEASURE(ActorLight, R->update(O));
#else
					if (R)		R->update			(O);
#endif
				}
			}
			for (u32 o_it=0; o_it<lstRenderables.size(); o_it++)
			{
#ifdef _XBOX
                ISpatial* spatial=lstRenderables[o_it];
                if (cordon_dynamic_profile::time_unchanged_sectors || (spatial->spatial.type & STYPEFLAG_INVALIDSECTOR)) {
                    ++cordon_dynamic_profile::timed_sectors;
                    XR_CORDON_MEASURE(Sector, spatial->spatial_updatesector());
                }
#else
				ISpatial*	spatial		= lstRenderables[o_it];		spatial->spatial_updatesector	();
#endif
				CSector*	sector		= (CSector*)spatial->spatial.sector	;
				if	(0==sector)										continue;	// disassociated from S/P structure
				if	(PortalTraverser.i_marker != sector->r_marker)	continue;	// inactive (untouched) sector
				for (u32 v_it=0; v_it<sector->r_frustums.size(); v_it++)
				{
					set_Frustum			(&(sector->r_frustums[v_it]));
					if (!View->testSphere_dirty(spatial->spatial.sphere.P,spatial->spatial.sphere.R))	continue;

					if (spatial->spatial.type & STYPE_RENDERABLE)
					{
						// renderable
						IRenderable*	renderable		= spatial->dcast_Renderable	();
						if (0==renderable)	{
							// It may be an glow
							CGlow*		glow				= dynamic_cast<CGlow*>(spatial);
							VERIFY							(glow);
#ifdef _XBOX
							XR_CORDON_MEASURE(GlowOrLight, L_Glows->add(glow));
#else
							L_Glows->add					(glow);
#endif
						} else {
							// Occlusion
							vis_data&		v_orig			= renderable->renderable.visual->vis;
							vis_data		v_copy			= v_orig;
							v_copy.box.xform				(renderable->renderable.xform);
#ifdef _XBOX
							BOOL bVisible;
							XR_CORDON_MEASURE(Occlusion, bVisible = HOM.visible(v_copy));
#else
							BOOL			bVisible		= HOM.visible(v_copy);
#endif
							v_orig.accept_frame				= v_copy.accept_frame;
							v_orig.marker					= v_copy.marker;
							v_orig.hom_frame				= v_copy.hom_frame;
							v_orig.hom_tested				= v_copy.hom_tested;
							if (!bVisible)					break;	// exit loop on frustums

							// rendering
							if (o_it==uID_LTRACK && renderable->renderable_ROS())	{
								// track lighting environment
								CROS_impl*		T = (CROS_impl*)renderable->renderable_ROS();
#ifdef _XBOX
								XR_CORDON_MEASURE(ObjectLight, T->update(renderable));
#else
								T->update			(renderable);
#endif
							}
#ifdef _XBOX
							++cordon_dynamic_profile::submissions;
                            XR_CORDON_MEASURE(Queue, {
                            const bool timed = r1_queue_breakdown::active;
                            const u64 begin = timed ? r1_queue_breakdown::now() : 0;
                            set_Object(renderable);
                            const u64 submit = timed ? r1_queue_breakdown::now() : 0;
                            {
                                xr_cell_dynamic::ObjectScope visible_area(spatial);
                                renderable->renderable_Render();
                            }
                            const u64 clear = timed ? r1_queue_breakdown::now() : 0;
                            set_Object(0);
                            if (timed)
                                r1_queue_breakdown::add(submit-begin,clear-submit,
                                    r1_queue_breakdown::now()-clear,spatial,renderable->renderable.visual->Type);
                            });
#else
							set_Object						(renderable);
							renderable->renderable_Render	();
							set_Object						(0);	//? is it needed at all
#endif
						}
					} else {
						VERIFY								(spatial->spatial.type & STYPE_LIGHTSOURCE);
						// lightsource
						light*			L					= (light*)	spatial->dcast_Light	();
						VERIFY								(L);
						if (L->spatial.sector)				{
							vis_data&		vis		= L->get_homdata	( );
#ifdef _XBOX
							XR_CORDON_MEASURE(GlowOrLight, if (HOM.visible(vis)) L_DB->add_light(L));
#else
							if	(HOM.visible(vis))	L_DB->add_light		(L);
#endif
						}
					}
					break;	// exit loop on frustums
				}
			}
		}

#ifdef _XBOX
		XR_R1_PASS(ShadowCalc);
	// Calculate miscelaneous stuff
#else
		// Calculate miscelaneous stuff
#endif
		L_Shadows->calculate								();
		L_Projector->calculate								();
	}
	else
	{
		set_Object											(0);
		/*
		g_pGameLevel->pHUD->Render_First					();	
		g_pGameLevel->pHUD->Render_Last						();	

		// Calculate miscelaneous stuff
		L_Shadows->calculate								();
		L_Projector->calculate								();
		*/
	}

	// End calc
#ifdef _XBOX
	XR_R1_PASS(Count);
#endif
	Device.Statistic->RenderCALC.End	();
}

void	CRender::rmNear		()
{
	IRender_Target* T	=	getTarget	();
	D3DVIEWPORT9 VP		=	{0,0,T->get_width(),T->get_height(),0,0.02f };
	CHK_DX				(HW.pDevice->SetViewport(&VP));
}
void	CRender::rmFar		()
{
	IRender_Target* T	=	getTarget	();
	D3DVIEWPORT9 VP		=	{0,0,T->get_width(),T->get_height(),0.99999f,1.f };
	CHK_DX				(HW.pDevice->SetViewport(&VP));
}
void	CRender::rmNormal	()
{
	IRender_Target* T	=	getTarget	();
	D3DVIEWPORT9 VP		= {0,0,T->get_width(),T->get_height(),0,1.f };
	CHK_DX				(HW.pDevice->SetViewport(&VP));
}

extern u32 g_r;
void	CRender::Render		()
{
	g_r											= 1;
#ifdef _XBOX
	XR_R1_PASS(TargetBegin);
#endif
	Device.Statistic->RenderDUMP.Begin();
	// Begin
#ifdef _XBOX
    if(render_clear_observer_xbox)render_clear_observer_xbox("clear_before");
#endif
	Target->Begin								();
#ifdef _XBOX
    if(render_clear_observer_xbox)render_clear_observer_xbox("clear_after");
#endif
	o.vis_intersect								= FALSE			;
	phase										= PHASE_NORMAL	;
#ifdef _XBOX
	XR_R1_PASS(Hud);
#endif
	r_dsgraph_render_hud						();				// hud
#ifdef _XBOX
	XR_R1_PASS(Opaque);
#endif
	r_dsgraph_render_graph						(0);			// normal level
#ifdef _XBOX
    if(render_stage_observer_xbox)render_stage_observer_xbox("opaque");
#endif
#ifdef _XBOX
	XR_R1_PASS(Details);
#endif
	if(Details)Details->Render					();				// grass / details
#ifdef _XBOX
    LARGE_INTEGER lod_start, lod_end;
    QueryPerformanceCounter(&lod_start);
#endif
	r_dsgraph_render_lods						(true,false);	// lods - FB
#ifdef _XBOX
    QueryPerformanceCounter(&lod_end);
    detail_lod_ticks += lod_end.QuadPart-lod_start.QuadPart;
#endif

#ifdef _XBOX
	XR_R1_PASS(Sky);
#endif
	g_pGamePersistent->Environment().RenderSky	();				// sky / sun
	g_pGamePersistent->Environment().RenderClouds	();				// clouds
#ifdef _XBOX
    if(render_stage_observer_xbox)render_stage_observer_xbox("sky");
#endif

#ifdef _XBOX
	XR_R1_PASS(Lighting);
#endif
	r_pmask										(true,false);	// disable priority "1"
	o.vis_intersect								= TRUE			;
	HOM.Disable									();
	L_Dynamic->render							();				// addititional light sources
	if(Wallmarks){
		g_r										= 0;
		Wallmarks->Render						();				// wallmarks has priority as normal geometry
	}
	HOM.Enable									();
	o.vis_intersect								= FALSE			;
	phase										= PHASE_NORMAL	;
	r_pmask										(true,true);	// enable priority "0" and "1"
#ifdef _XBOX
	XR_R1_PASS(Secondary);
#endif
	if(L_Shadows)L_Shadows->render				();				// ... and shadows
	r_dsgraph_render_lods						(false,true);	// lods - FB
	r_dsgraph_render_graph						(1);			// normal level, secondary priority
#ifdef _XBOX
    if(post_static_observer_xbox)post_static_observer_xbox("post_static");
#endif
#ifdef _XBOX
	XR_R1_PASS(Sorted);
#endif
	PortalTraverser.fade_render					();				// faded-portals
	r_dsgraph_render_sorted						();				// strict-sorted geoms
#ifdef _XBOX
    if(late_stage_observer_xbox)late_stage_observer_xbox("sorted");
#endif
#ifdef _XBOX
	XR_R1_PASS(Glows);
#endif
	if(L_Glows)L_Glows->Render					();				// glows
#ifdef _XBOX
    if(late_stage_observer_xbox)late_stage_observer_xbox("glows");
#endif
#ifdef _XBOX
	XR_R1_PASS(Flares);
#endif
	g_pGamePersistent->Environment().RenderFlares	();				// lens-flares
#ifdef _XBOX
    if(late_stage_observer_xbox)late_stage_observer_xbox("flares");
#endif
#ifdef _XBOX
	XR_R1_PASS(Weather);
#endif
	g_pGamePersistent->Environment().RenderLast	();				// rain/thunder-bolts
#ifdef _XBOX
    if(late_stage_observer_xbox)late_stage_observer_xbox("weather");
#endif

	// Postprocess, if necessary
#ifdef _XBOX
	XR_R1_PASS(TargetEnd);
#endif
	Target->End									();
#ifdef _XBOX
    if(late_stage_observer_xbox)late_stage_observer_xbox("target_end");
#endif
	if (L_Projector) L_Projector->finalize		();
#ifdef _XBOX
    if(late_stage_observer_xbox)late_stage_observer_xbox("projector_end");
#endif

	// HUD
#ifdef _XBOX
	XR_R1_PASS(Count);
#endif
	Device.Statistic->RenderDUMP.End	();
}

void	CRender::ApplyBlur4		(FVF::TL4uv* pv, u32 w, u32 h, float k)
{
	float	_w					= float(w);
	float	_h					= float(h);
	float	kw					= (1.f/_w)*k;
	float	kh					= (1.f/_h)*k;
	Fvector2					p0,p1;
	p0.set						(.5f/_w, .5f/_h);
	p1.set						((_w+.5f)/_w, (_h+.5f)/_h );
	u32		_c					= 0xffffffff;

	// Fill vertex buffer
	pv->p.set(EPS,			float(_h+EPS),	EPS,1.f); pv->color=_c; pv->uv[0].set(p0.x-kw,p1.y-kh);pv->uv[1].set(p0.x+kw,p1.y+kh);pv->uv[2].set(p0.x+kw,p1.y-kh);pv->uv[3].set(p0.x-kw,p1.y+kh);pv++;
	pv->p.set(EPS,			EPS,			EPS,1.f); pv->color=_c; pv->uv[0].set(p0.x-kw,p0.y-kh);pv->uv[1].set(p0.x+kw,p0.y+kh);pv->uv[2].set(p0.x+kw,p0.y-kh);pv->uv[3].set(p0.x-kw,p0.y+kh);pv++;
	pv->p.set(float(_w+EPS),float(_h+EPS),	EPS,1.f); pv->color=_c; pv->uv[0].set(p1.x-kw,p1.y-kh);pv->uv[1].set(p1.x+kw,p1.y+kh);pv->uv[2].set(p1.x+kw,p1.y-kh);pv->uv[3].set(p1.x-kw,p1.y+kh);pv++;
	pv->p.set(float(_w+EPS),EPS,			EPS,1.f); pv->color=_c; pv->uv[0].set(p1.x-kw,p0.y-kh);pv->uv[1].set(p1.x+kw,p0.y+kh);pv->uv[2].set(p1.x+kw,p0.y-kh);pv->uv[3].set(p1.x-kw,p0.y+kh);pv++;
}

#include "..\GameFont.h"
void	CRender::Statistics	(CGameFont* _F)
{
	CGameFont&	F	= *_F;
	F.OutNext	(" **** Occ-Q(%03.1f) **** ",100.f*f32(stats.o_culled)/f32(stats.o_queries?stats.o_queries:1));
	F.OutNext	(" total  : %2d",	stats.o_queries	);	stats.o_queries = 0;
	F.OutNext	(" culled : %2d",	stats.o_culled	);	stats.o_culled	= 0;
	F.OutSkip	();
#ifdef DEBUG
	HOM.stats	();
#endif
}

#pragma comment(lib,"d3dx9.lib")
HRESULT	CRender::shader_compile			(
		LPCSTR							name,
		LPCSTR                          pSrcData,
		UINT                            SrcDataLen,
		void*							_pDefines,
		void*							_pInclude,
		LPCSTR                          pFunctionName,
		LPCSTR                          pTarget,
		DWORD                           Flags,
		void*							_ppShader,
		void*							_ppErrorMsgs,
		void*							_ppConstantTable)
{
#ifdef _XBOX
    HRESULT _result=E_INVALIDARG;
    // The original VS exports TEXCOORD0 and COLOR0 consecutively. An unused
    // TEXCOORD1 in these PS inputs otherwise moves COLOR0 to the wrong slot.
    const bool plain = 0==xr_strcmp(pFunctionName,"main_ps_1_1");
    const bool nativeFog = 0==xr_strcmp(pFunctionName,"xr_native_fog_ps");
    const bool repairModelInput = cordon_native_model_inputs() &&
        0==xr_strcmp(name,"model_def_lq") && (plain || nativeFog);
    if ((repairModelInput || (plain && 0==xr_strcmp(name,"base_lplanes"))) &&
        0==strncmp(pTarget,"ps_",3)) {
        D3DXMACRO native_defines[128];
        if (xr_r1_build_shader_macros_xbox((const D3DXMACRO*)_pDefines,
            o.forceskinw!=0,m_skinning,native_defines,128)) {
            D3DXSHADER_COMPILE_PARAMETERS parameters;
            ZeroMemory(&parameters,sizeof(parameters));
            parameters.Flags=D3DXSHADEREX_REMOVE_UNUSED_PS_INPUTS;
#ifdef D3DXSHADER_USE_LEGACY_D3DX9_31_DLL
            Flags|=D3DXSHADER_USE_LEGACY_D3DX9_31_DLL;
#endif
            _result=D3DXCompileShaderEx(pSrcData,SrcDataLen,native_defines,
                (ID3DXInclude*)_pInclude,pFunctionName,pTarget,Flags,
                (ID3DXBuffer**)_ppShader,(ID3DXBuffer**)_ppErrorMsgs,
                (ID3DXConstantTable**)_ppConstantTable,&parameters);
            _RELEASE(parameters.pUPDBBuffer);
            if (repairModelInput) Msg("R1_MODEL_INPUTS shader=%s profile=%s compact=1 hr=%08x",name,pTarget,u32(_result));
        }
    } else {
	_result = xr_r1_shader_compile_xbox(o.forceskinw != 0,
		m_skinning, pSrcData, SrcDataLen, (const D3DXMACRO*)_pDefines,
		(ID3DXInclude*)_pInclude, pFunctionName, pTarget, Flags,
		(ID3DXBuffer**)_ppShader, (ID3DXBuffer**)_ppErrorMsgs,
		(ID3DXConstantTable**)_ppConstantTable);
    }
#else
	D3DXMACRO						defines			[128];
	int								def_it			= 0;
	CONST D3DXMACRO*                pDefines		= (CONST D3DXMACRO*)	_pDefines;
	if (pDefines)	{
		// transfer existing defines
		for (;;def_it++)	{
			if (0==pDefines[def_it].Name)	break;
			defines[def_it]			= pDefines[def_it];
		}
	}
	// options
	if (o.forceskinw)		{
		defines[def_it].Name		=	"SKIN_COLOR";
		defines[def_it].Definition	=	"1";
		def_it						++;
	}
	if (m_skinning<0)		{
		defines[def_it].Name		=	"SKIN_NONE";
		defines[def_it].Definition	=	"1";
		def_it						++;
	}
	if (0==m_skinning)		{
		defines[def_it].Name		=	"SKIN_0";
		defines[def_it].Definition	=	"1";
		def_it						++;
	}
	if (1==m_skinning)		{
		defines[def_it].Name		=	"SKIN_1";
		defines[def_it].Definition	=	"1";
		def_it						++;
	}
	if (2==m_skinning)		{
		defines[def_it].Name		=	"SKIN_2";
		defines[def_it].Definition	=	"1";
		def_it						++;
	}
	// finish
	defines[def_it].Name			=	0;
	defines[def_it].Definition		=	0;
	def_it							++;
	R_ASSERT						(def_it<128);

	LPD3DXINCLUDE                   pInclude		= (LPD3DXINCLUDE)		_pInclude;
	LPD3DXBUFFER*                   ppShader		= (LPD3DXBUFFER*)		_ppShader;
	LPD3DXBUFFER*                   ppErrorMsgs		= (LPD3DXBUFFER*)		_ppErrorMsgs;
	LPD3DXCONSTANTTABLE*            ppConstantTable	= (LPD3DXCONSTANTTABLE*)_ppConstantTable;
#ifdef	D3DXSHADER_USE_LEGACY_D3DX9_31_DLL	//	December 2006 and later
	HRESULT		_result	= D3DXCompileShader(pSrcData,SrcDataLen,defines,pInclude,pFunctionName,pTarget,Flags|D3DXSHADER_USE_LEGACY_D3DX9_31_DLL,ppShader,ppErrorMsgs,ppConstantTable);
#else
	HRESULT		_result	= D3DXCompileShader(pSrcData,SrcDataLen,defines,pInclude,pFunctionName,pTarget,Flags,ppShader,ppErrorMsgs,ppConstantTable);
#endif
#endif

	if (SUCCEEDED(_result) && o.disasm)
	{
		ID3DXBuffer*		code	= *((LPD3DXBUFFER*)_ppShader);
		ID3DXBuffer*		disasm	= 0;
		D3DXDisassembleShader		(LPDWORD(code->GetBufferPointer()), FALSE, 0, &disasm );
		string_path			dname;
		strconcat			(sizeof(dname),dname,"disasm\\",name,('v'==pTarget[0])?".vs":".ps" );
		IWriter*			W		= FS.w_open("$logs$",dname);
		W->w				(disasm->GetBufferPointer(),disasm->GetBufferSize());
		FS.w_close			(W);
		_RELEASE			(disasm);
	}
	return		_result;
}

