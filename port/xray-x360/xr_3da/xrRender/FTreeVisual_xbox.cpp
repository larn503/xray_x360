// Native R1 counterpart; ordinary Windows source stays unchanged.
#ifndef _XBOX
#error Native R1 source requires the Xbox build
#endif
#include "stdafx.h"
#if defined(_XBOX) && RENDER==R_R1
#include "../xrRender_R1/level_vertex_binding_xbox.h"
#include "../xrRender_R1/cell_geometry_binding_xbox.h"
#endif
#pragma hdrstop

#include "..\igame_persistent.h"
#include "..\igame_level.h"
#include "..\environment.h"
#include "..\fmesh.h"

#include "ftreevisual.h"

#include "ogf_tree_lod_le.h"
#include "ogf_geometry_xbox.h"
#include "../xrRender_R1/r1_ff_vertex.h"

// XR_TREE_LOD_BEGIN tree_constant_lifetime
namespace {
shared_str					m_xform		;
shared_str					m_xform_v	;
shared_str					c_consts	;
shared_str					c_wave		;
shared_str					c_wind		;
shared_str					c_c_bias	;
shared_str					c_c_scale	;
shared_str					c_c_sun		;
}

void xr_r1_release_tree_constants_xbox()
{
    if (!*m_xform)
        return;
    m_xform=NULL;
    m_xform_v=NULL;
    c_consts=NULL;
    c_wave=NULL;
    c_wind=NULL;
    c_c_bias=NULL;
    c_c_scale=NULL;
    c_c_sun=NULL;
    Msg("XBOX_R1_TREE_CONSTANT_LIFETIME_CLEAR names=8");
}

// XR_TREE_LOD_END tree_constant_lifetime
FTreeVisual::FTreeVisual	(void)
{
}

FTreeVisual::~FTreeVisual	(void)
{
}

void FTreeVisual::Release	()
{
	IRender_Visual::Release	();
}

void FTreeVisual::Load		(const char* N, IReader *data, u32 dwFlags)
{
	IRender_Visual::Load		(N,data,dwFlags);

	D3DVERTEXELEMENT9*	vFormat	= NULL;

// XR_TREE_LOD_BEGIN tree_load

    xr_ogf_geometry_fields geometry;
    xr_ogf_tree_fields tree;
    if(!data || !xr_ogf_read_geometry_le(*data,&geometry) ||
       !xr_ogf_geometry_buffers_valid(geometry,RImplementation.DCL,RImplementation.VB,RImplementation.IB,xr_level_vertices_xbox.source_bytes)) {
        FATAL("R1 tree invalid geometry container/pool/range/index");return;
    }
    if(!xr_ogf_read_tree_le(*data,&tree)) {
        FATAL("R1 tree invalid TREEDEF2 size/finite fields");return;
    }
    vBase=geometry.vertex_base;vCount=geometry.vertex_count;
    iBase=geometry.index_base;iCount=geometry.index_count;dwPrimitives=iCount/3;
    VERIFY(NULL==p_rm_Vertices && NULL==p_rm_Indices);
    p_rm_Vertices=RImplementation.getVB(geometry.vertex_buffer);p_rm_Vertices->AddRef();
    p_rm_Indices=RImplementation.getIB(geometry.index_buffer);p_rm_Indices->AddRef();
    vFormat=RImplementation.getVB_Format(geometry.vertex_buffer);
    for(unsigned row=0;row<4;++row)for(unsigned col=0;col<4;++col)
        xform.m[row][col]=tree.transform[row*4+col];
    c_scale.rgb.set(tree.scale[0],tree.scale[1],tree.scale[2]);c_scale.hemi=tree.scale[3];c_scale.sun=tree.scale[4];
    c_bias.rgb.set(tree.bias[0],tree.bias[1],tree.bias[2]);c_bias.hemi=tree.bias[3];c_bias.sun=tree.bias[4];
    c_scale.rgb.mul(.5f);c_scale.hemi*=.5f;c_scale.sun*=.5f;
    c_bias.rgb.mul(.5f);c_bias.hemi*=.5f;c_bias.sun*=.5f;
    // Preserve the actual shader declaration (including packed tree data).
    // The FF adapter still rejects unsupported declarations at an FF draw.
    rm_geom.create(vFormat,p_rm_Vertices,p_rm_Indices);
    rm_geom->vertex_space_xbox=xr_r1_ff_vertex::object_position;

// XR_TREE_LOD_END tree_load
// XR_TREE_LOD_BEGIN tree_constant_attach
    // The backend uses interned names for constant lookup on every draw.
    if (!*m_xform) {
        m_xform="m_xform";
        m_xform_v="m_xform_v";
        c_consts="consts";
        c_wave="wave";
        c_wind="wind";
        c_c_bias="c_bias";
        c_c_scale="c_scale";
        c_c_sun="c_sun";
    }
// XR_TREE_LOD_END tree_constant_attach
}

struct	FTreeVisual_setup
{
	u32			dwFrame;
	float		scale;
	Fvector4	wave;
	Fvector4	wind;

	FTreeVisual_setup() 
	{
		dwFrame	= 0;
	}

	void		calculate	()
	{
		dwFrame					= Device.dwFrame;

		// Calc wind-vector3, scale
		float	tm_rot			= PI_MUL_2*Device.fTimeGlobal/ps_r__Tree_w_rot;
		wind.set				(_sin(tm_rot),0,_cos(tm_rot),0);	wind.normalize	();	wind.mul(ps_r__Tree_w_amp);	// dir1*amplitude
		scale					= 1.f/float(FTreeVisual_quant);

		// setup constants
		wave.set				(ps_r__Tree_Wave.x,	ps_r__Tree_Wave.y,	ps_r__Tree_Wave.z,	Device.fTimeGlobal*ps_r__Tree_w_speed);			// wave
		wave.div				(PI_MUL_2);
	}
};

void FTreeVisual::Render	(float LOD)
{
	static FTreeVisual_setup	tvs;
	if (tvs.dwFrame!=Device.dwFrame)	tvs.calculate();
	// setup constants
#if RENDER==R_R2
	Fmatrix					xform_v			;
							xform_v.mul_43	(RCache.get_xform_view(),xform);
							RCache.set_c	(m_xform_v,	xform_v);									// matrix
#endif
	float	s				= ps_r__Tree_SBC;
	RCache.set_c			(m_xform,	xform);														// matrix
	RCache.set_c			(c_consts,	tvs.scale,tvs.scale,0,0);									// consts/scale
	RCache.set_c			(c_wave,	tvs.wave);													// wave
	RCache.set_c			(c_wind,	tvs.wind);													// wind
#if RENDER==R_R2
	s *= 1.3333f;
	RCache.set_c			(c_c_scale,	s*c_scale.rgb.x,	s*c_scale.rgb.y,	s*c_scale.rgb.z,	s*c_scale.hemi);	// scale
	RCache.set_c			(c_c_bias,	s*c_bias.rgb.x,		s*c_bias.rgb.y,		s*c_bias.rgb.z,		s*c_bias.hemi);		// bias
#else
	CEnvDescriptor&	desc	= g_pGamePersistent->Environment().CurrentEnv;
	RCache.set_c			(c_c_scale,	s*c_scale.rgb.x,					s*c_scale.rgb.y,					s*c_scale.rgb.z,				s*c_scale.hemi);	// scale
	RCache.set_c			(c_c_bias,	s*c_bias.rgb.x + desc.ambient.x,	s*c_bias.rgb.y + desc.ambient.y,	s*c_bias.rgb.z+desc.ambient.z,	s*c_bias.hemi);		// bias
#endif
	RCache.set_c			(c_c_sun,	s*c_scale.sun,  s*c_bias.sun,0,0);							// sun
}

#define PCOPY(a)	a = pFrom->a
void	FTreeVisual::Copy	(IRender_Visual *pSrc)
{
	IRender_Visual::Copy	(pSrc);

	FTreeVisual	*pFrom		= dynamic_cast<FTreeVisual*> (pSrc);

	PCOPY(rm_geom);

	PCOPY(p_rm_Vertices);	if (p_rm_Vertices) p_rm_Vertices->AddRef();

	PCOPY(vBase);
	PCOPY(vCount);

	PCOPY(p_rm_Indices);	if (p_rm_Indices) p_rm_Indices->AddRef();

	PCOPY(iBase);
	PCOPY(iCount);
	PCOPY(dwPrimitives);

	PCOPY(xform);
	PCOPY(c_scale);
	PCOPY(c_bias);
}

//-----------------------------------------------------------------------------------
// Stripified Tree
//-----------------------------------------------------------------------------------
FTreeVisual_ST::FTreeVisual_ST	(void)
{
}
FTreeVisual_ST::~FTreeVisual_ST	(void)
{
}
void FTreeVisual_ST::Release	()
{
	inherited::Release			();
}
void FTreeVisual_ST::Load		(const char* N, IReader *data, u32 dwFlags)
{
	inherited::Load				(N,data,dwFlags);
}
void FTreeVisual_ST::Render		(float LOD)
{
	inherited::Render			(LOD);
	#if defined(_XBOX) && RENDER==R_R1
    u32 base=vBase, indexBase=iBase;
    if (xr_cell_geometry_xbox.draw && xr_cell_geometry_xbox.draw(this,&*rm_geom,0,dwPrimitives)) return;
    if (!xr_set_level_geometry_xbox(rm_geom,vBase,vCount,base,iBase,iCount,indexBase)) {
        FATAL("R1 streamed geometry upload failed");
        return;
    }
    RCache.Render(D3DPT_TRIANGLELIST,base,0,vCount,indexBase,dwPrimitives);
#else
    RCache.set_Geometry			(rm_geom);
	RCache.Render				(D3DPT_TRIANGLELIST,vBase,0,vCount,iBase,dwPrimitives);
#endif
	RCache.stat.r.s_flora.add	(vCount);
}
void FTreeVisual_ST::Copy		(IRender_Visual *pSrc)
{
	inherited::Copy				(pSrc);
}

//-----------------------------------------------------------------------------------
// Progressive Tree
//-----------------------------------------------------------------------------------
FTreeVisual_PM::FTreeVisual_PM(void)
{
	pSWI						= 0;
	last_lod					= 0;
}
FTreeVisual_PM::~FTreeVisual_PM(void)
{
}
void FTreeVisual_PM::Release	()
{
	inherited::Release			();
}
void FTreeVisual_PM::Load		(const char* N, IReader *data, u32 dwFlags)
{
	inherited::Load				(N,data,dwFlags);
// XR_TREE_LOD_BEGIN tree_swi

    unsigned id=0;
    if(!xr_ogf_read_swi_reference_le(*data,&id) || id>=RImplementation.SWIs.size()) {
        FATAL("R1 tree invalid SWICONTAINER reference");return;
    }
    pSWI=RImplementation.getSWI(id);
    if(!pSWI || !pSWI->count || !pSWI->sw) {
        FATAL("R1 tree empty slide-window pool");return;
    }
    xr_level_index_view view;
    const u8* indices=view.open(p_rm_Indices,iBase,iCount);
    if(!indices) {
        FATAL("R1 tree cannot map real index buffer");return;
    }
    bool good=true;
    for(unsigned i=0;i<pSWI->count;++i){
        const FSlideWindow& w=pSWI->sw[i];
        if(!xr_ogf_tree_window_valid(w.offset,w.num_tris,w.num_verts,vCount,iCount,indices,iCount*2)) {
            Msg("R1_TREE_INVALID stage=slide_window id=%u window=%u",id,i);good=false;break;
        }
    }
    const bool unlocked=view.close();
    if(!good || !unlocked){FATAL("R1 tree invalid slide-window bounds/indices");return;}
// XR_TREE_LOD_END tree_swi
}
extern "C" void xr_tree_index_span(unsigned full,unsigned first,unsigned length,unsigned& start,unsigned& count);
void FTreeVisual_PM::Render		(float LOD)
{
	inherited::Render			(LOD);
// XR_TREE_LOD_BEGIN tree_render_bounds

    unsigned lod_bits;memcpy(&lod_bits,&LOD,4);
    if((lod_bits&0x7F800000u)==0x7F800000u || LOD>1.f || !pSWI || !pSWI->count || !pSWI->sw) {
        FATAL("R1 tree invalid render LOD/window state");return;
    }
    int lod_id=last_lod;
    if(LOD>=0.f){
        const float scaled=(1.f-LOD)*float(pSWI->count-1)+0.5f;
        if(!(scaled>=0.f && scaled<2147483648.f)){FATAL("R1 tree LOD conversion overflow");return;}
        lod_id=iFloor(scaled);last_lod=lod_id;
    }
    if(lod_id<0 || unsigned(lod_id)>=pSWI->count){FATAL("R1 tree slide-window index out of range");return;}
// XR_TREE_LOD_END tree_render_bounds
	FSlideWindow& SW			= pSWI->sw[lod_id];
	#if defined(_XBOX) && RENDER==R_R1
    u32 base=vBase, indexBase=iBase;
    if (xr_cell_geometry_xbox.draw && xr_cell_geometry_xbox.draw(this,&*rm_geom,SW.offset/3,SW.num_tris)) return;
    u32 first,count;
    xr_tree_index_span(iCount,SW.offset,3u*SW.num_tris,first,count);
    if (!xr_set_level_geometry_xbox(rm_geom,vBase,vCount,base,iBase+first,count,indexBase)) {
        FATAL("R1 streamed geometry upload failed");
        return;
    }
    RCache.Render(D3DPT_TRIANGLELIST,base,0,SW.num_verts,indexBase+(SW.offset-first),SW.num_tris);
#else
    RCache.set_Geometry			(rm_geom);
	RCache.Render				(D3DPT_TRIANGLELIST,vBase,0,SW.num_verts,iBase+SW.offset,SW.num_tris);
#endif
	RCache.stat.r.s_flora.add	(SW.num_verts);
}
void FTreeVisual_PM::Copy		(IRender_Visual *pSrc)
{
	inherited::Copy				(pSrc);
	FTreeVisual_PM	*pFrom		= dynamic_cast<FTreeVisual_PM*> (pSrc);
	PCOPY						(pSWI);
}

