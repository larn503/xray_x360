// GlowManager.cpp: implementation of the CGlowManager class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#include "r1_ff_geometry_xbox.h"
#include "level_records_le.h"
#endif
#include "..\igame_persistent.h"
#include "..\environment.h"
#include "..\x_ray.h"
#include "..\GameFont.h"
#include "GlowManager.h"
#include "..\xr_object.h"
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
#include "static_spatial_services_xbox.h"
#include "static_scene_assets_xbox.h"
#include "static_records_le.h"
#include "../xrRender/r__sector.h"
#define XR_GLOW_TEST_BUDGET 16 // original R1 default; no dynamic colliders
#else
#define XR_GLOW_TEST_BUDGET ps_r1_GlowsPerFrame
#endif

#define FADE_SCALE_UP		4096.f
#define FADE_SCALE_DOWN		1024.f
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
#define MAX_GlowsDist1 xr_r1_static_glow_far()
#else
#define MAX_GlowsDist1		float(g_pGamePersistent->Environment().CurrentEnv.far_plane)
#endif
#define MAX_GlowsDist2		float(MAX_GlowsDist1*MAX_GlowsDist1)


//////////////////////////////////////////////////////////////////////
CGlow::CGlow		()		: ISpatial(g_SpatialSpace)
{
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
    xr_r1_static_glow_created(this);
#endif
	flags.bActive	= false;
	position.set	(0,0,0);
	direction.set	(0,0,0);
	radius			= 0.1f;
	color.set		(1,1,1,1);
	bTestResult		= FALSE;
	fade			= 1.f;
	dwFrame			= 0;
	spatial.type	= STYPE_RENDERABLE;
}
CGlow::~CGlow()
{
	set_active		(false);
	shader.destroy	();
}

void	CGlow::set_active		(bool a)				
{
	if (a)
	{
		if (flags.bActive)					return;
		flags.bActive						= true;
		spatial_register					();
	}
	else
	{
		if (!flags.bActive)					return;
		flags.bActive						= false;
		spatial_unregister					();
	}
}

bool	CGlow::get_active		()					{return flags.bActive;}
void	CGlow::set_position		(const Fvector& P)	{
	if (position.similar(P))	return;
	position.set				(P);
	spatial_move				();
};
void	CGlow::set_direction	(const Fvector& D)	{
	direction.normalize_safe	(D);
};
void	CGlow::set_radius		(float R)			{
	if (fsimilar(radius,R))		return;
	radius						= R;
	spatial_move				();
};
void	CGlow::set_texture		(LPCSTR name)		{
	shader.create				("effects\\glow",name);
}
void	CGlow::set_color		(const Fcolor& C)	{
	color						= C;
}
void	CGlow::set_color		(float r, float g, float b)	{
	color.set					(r,g,b,1);
}
void	CGlow::spatial_move		()
{
	spatial.sphere.set			(position,radius);
	ISpatial::spatial_move		();
}
//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

CGlowManager::CGlowManager()
{
}

CGlowManager::~CGlowManager	()
{
}

void CGlowManager::Load		(IReader* fs)
{
#ifdef _XBOX
#ifndef XR_R1_STATIC_SCENE
    u32 native_count=0;
    R_ASSERT2(XrR1LevelRecords::glows(fs->pointer(),fs->length(),u32(RImplementation.Shaders.size()),native_count),"Invalid native glow table");
#endif
#endif
	// glows itself
	u32 size	= fs->length();
	R_ASSERT	(size);
	u32 one		= 4*sizeof(float)+1*sizeof(u16);
	R_ASSERT	(size%one == 0);
	u32 count	= size/one;
#ifdef _XBOX
#ifndef XR_R1_STATIC_SCENE
    R_ASSERT(count==native_count);
#endif
#endif
	Glows.reserve(count);

	for (;count;count--)
	{
		CGlow* G			= xr_new<CGlow>();
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
        u8 bytes[18];fs->r(bytes,sizeof(bytes));xr_r1_glow_fields decoded;
        R_ASSERT2(xr_r1_decode_glow_le(bytes,sizeof(bytes),xr_r1_static_assets().Shaders.size(),&decoded),"Invalid original glow fields");
        G->position.set(decoded.position[0],decoded.position[1],decoded.position[2]);G->radius=decoded.radius;
        G->spatial.sphere.set(G->position,G->radius);G->direction.set(0,0,0);
        G->shader=xr_r1_static_assets().getShader(decoded.shader);native_shader_ids.push_back(decoded.shader);
#else
#ifdef _XBOX
        u8 bytes[18];fs->r(bytes,sizeof(bytes));xr_r1_glow_fields decoded;
        R_ASSERT2(xr_r1_decode_glow_le(bytes,sizeof(bytes),u32(RImplementation.Shaders.size()),&decoded),"Invalid native glow fields");
        G->position.set(decoded.position[0],decoded.position[1],decoded.position[2]);G->radius=decoded.radius;
        G->spatial.sphere.set(G->position,G->radius);G->direction.set(0,0,0);
        G->shader=RImplementation.getShader(decoded.shader);
#else
		fs->r				(&G->position,	3*sizeof(float));
		fs->r				(&G->radius,	1*sizeof(float));
		G->spatial.sphere.set(G->position, G->radius);
		G->direction.set	( 0,0,0 );

		u16 S				= fs->r_u16();
		G->shader			= ::RImplementation.getShader(S);
#endif

#endif

		G->fade				= 255.f;
		G->dwFrame			= 0x0;
		G->bTestResult		= TRUE;

		G->spatial.type		= STYPE_RENDERABLE;

		G->set_active		(true);

		Glows.push_back		(G);
	}
	dwTestID		= 0;

#ifdef _XBOX
	R_ASSERT2(xr_r1_create_ff_geometry_xbox(hGeom,xr_r1_ff_lit,RCache.Vertex.Buffer(),RCache.QuadIB),"Xbox R1 geometry creation failed");
#else
	hGeom.create	(FVF::F_LIT,RCache.Vertex.Buffer(),RCache.QuadIB);
#endif
}

void CGlowManager::Unload	()
{
	// glows
	SelectedToTest_2.clear	();
	SelectedToTest_1.clear	();
	SelectedToTest_0.clear	();
	Selected.clear			();
	Glows.clear				();
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
    native_shader_ids.clear_and_free();
#endif
}

IC bool glow_compare	(ref_glow g1, ref_glow g2)
{	return ((CGlow*)g1._get())->shader < ((CGlow*)g2._get())->shader; }

void CGlowManager::add	(ref_glow G_)
{
	CGlow*	G		= (CGlow*)	G_._get		();
	if (G->dwFrame	==Device.dwFrame)		return;
	G->dwFrame		= Device.dwFrame;
#if defined(DEBUG) && !defined(XR_R1_STATIC_SCENE)
	Device.Statistic->RenderDUMP_Glows.Begin();
#endif

	float	dt		= Device.fTimeDelta;
	float	dlim2	= MAX_GlowsDist2;

	float	range = Device.vCameraPosition.distance_to_sqr	(G->spatial.sphere.P);
	if (range < dlim2) 
	{
		// 2. Use result of test
		if (G->bTestResult) {
			G->fade -= dt*FADE_SCALE_DOWN;
			if (G->fade<1.)		G->fade = 1;
		} else {
			G->fade	+= dt*FADE_SCALE_UP;
			if (G->fade>255.f)	G->fade = 255.f;
		}

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
        ++native_frame.selected;
#endif
		Selected.push_back(G);
		return;
	}
	G->fade -= dt*FADE_SCALE_DOWN;
	if (G->fade<1.) G->fade = 1;
#if defined(DEBUG) && !defined(XR_R1_STATIC_SCENE)
	Device.Statistic->RenderDUMP_Glows.End();
#endif
}

IC void FillSprite	(FVF::LIT*& pv, const Fvector& pos, float r, u32 clr)
{
	const Fvector& T 	= Device.vCameraTop;
	const Fvector& R 	= Device.vCameraRight;
	Fvector		Vr, Vt;
	Vr.mul 		(R,r);
	Vt.mul		(T,r);

	Fvector 	a,b,c,d;
	a.sub		(Vt,Vr);
	b.add		(Vt,Vr);
	c.invert	(a);
	d.invert	(b);
	pv->set		(d.x+pos.x,d.y+pos.y,d.z+pos.z, clr, 0.f,1.f);	pv++;
	pv->set		(a.x+pos.x,a.y+pos.y,a.z+pos.z, clr, 0.f,0.f);	pv++;
	pv->set		(c.x+pos.x,c.y+pos.y,c.z+pos.z, clr, 1.f,1.f);	pv++;
	pv->set		(b.x+pos.x,b.y+pos.y,b.z+pos.z,	clr, 1.f,0.f);	pv++;
}

void CGlowManager::Render			()
{
	if (Selected.empty())					return		;
	RCache.set_xform_world					(Fidentity)	;

#if !defined(_XBOX) || !defined(XR_R1_STATIC_SCENE)
	Device.Statistic->RenderDUMP_Glows.Begin	();
#endif
	render_sw								();
#if !defined(_XBOX) || !defined(XR_R1_STATIC_SCENE)
	Device.Statistic->RenderDUMP_Glows.End	();
#endif
}

void CGlowManager::render_sw		()
{
	// 0. save main view and disable
#if !defined(_XBOX) || !defined(XR_R1_STATIC_SCENE)
	CObject*	o_main		= g_pGameLevel->CurrentViewEntity();
#endif

	// 1. Test some number of glows
	Fvector start	= Device.vCameraPosition;
	for (int i=0; i<XR_GLOW_TEST_BUDGET; i++,dwTestID++)
	{
		u32	ID		= dwTestID%Selected.size();
		CGlow&	G	= *( (CGlow*)Selected[ID]._get() );
		if (G.dwFrame=='test')	break;
		G.dwFrame	=	'test';
		Fvector		dir;
		dir.sub		(G.spatial.sphere.P,start); float range = dir.magnitude();
		if (range>EPS_S)	{
			dir.div		(range);
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
            ++native_frame.tests;
            G.bTestResult=xr_r1_static_glow_ray(start,dir,range,&G.RayCache);
            if (G.bTestResult) ++native_frame.blocked;
#else
			G.bTestResult = g_pGameLevel->ObjectSpace.RayTest(start,dir,range,collide::rqtBoth,&G.RayCache,o_main);
#endif
		}
	}

	// 2. Render selected
	render_selected			();
}

void CGlowManager::render_hw		()
{
	// 0. query result from 'SelectedToTest_2'
	SelectedToTest_2		= SelectedToTest_1;
	SelectedToTest_1		= SelectedToTest_0;
	SelectedToTest_0.clear_not_free	();

	// 1. Sort into two parts - 1(selected-to-test)[to-test], 2(selected)[just-draw]
	// Fvector &start	= Device.vCameraPosition;
	for (int i=0; (i<XR_GLOW_TEST_BUDGET) && Selected.size(); i++,dwTestID++)
	{
		u32	ID		= dwTestID%Selected.size();
		SelectedToTest_0.push_back	(Selected[ID]);
		Selected.erase	(Selected.begin()+ID);
	}

	// 2. Render selected
	render_selected			();

	// 
}

void CGlowManager::render_selected()
{
	// 2. Sort by shader
	std::sort		(Selected.begin(),Selected.end(),glow_compare);

	FVF::LIT		*pv;

	u32				pos = 0, count;
	ref_shader		T;

	Fplane			NP;
	NP.build		(Device.vCameraPosition,Device.vCameraDirection);

	float		dlim2	= MAX_GlowsDist2;
	for (;pos<Selected.size();) 
	{
		T		= ((CGlow*)Selected[pos]._get())->shader;
		count	= 0;
		while	((pos+count<Selected.size()) && (((CGlow*)Selected[pos+count]._get())->shader==T)) count++;

		u32		vOffset;
		u32		end		= pos+count;
		FVF::LIT* pvs	= pv = (FVF::LIT*) RCache.Vertex.Lock(count*4,hGeom->vb_stride,vOffset);
		for (; pos<end; pos++)
		{
			// Cull invisible 
			CGlow&	G					= *( (CGlow*)Selected[pos]._get() );
			if (G.fade<=1.f)			continue;

			// Now perform dotproduct if need it
			float	scale	= 1.f, dist_sq;
			Fvector	dir;
			dir.sub			(Device.vCameraPosition,G.position);
			dist_sq			= dir.square_magnitude();
			if (G.direction.square_magnitude()>EPS)	{
				dir.div			(_sqrt(dist_sq));
				scale			= dir.dotproduct(G.direction);
			}
			if (G.fade*scale<=1.f)		continue;

			// near fade
			float dist_np	= NP.distance(G.position)-VIEWPORT_NEAR;
			float snear		= dist_np/0.15f;	clamp	(snear,0.f,1.f);
			scale			*=	snear;
			if (G.fade*scale<=1.f)		continue;

			u32 C			= iFloor(G.fade*scale*(1-(dist_sq/dlim2)));
			u32 clr			= color_rgba(C,C,C,C);
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
            if (Device.dwFrame%60==59) {
                unsigned id=0;while (id<Glows.size() && Glows[id]._get()!=&G) ++id;
                R_ASSERT(id<Glows.size());
                Msg("R1_ORIGINAL_GLOW_SPRITE frame=%u glow=%u shader=%u fade=%.9g scale=%.9g dist_sq=%.9g color=%08x blocked=%u vertex_offset=%u stride=%u",
                    Device.dwFrame,id,native_shader_ids[id],G.fade,scale,dist_sq,clr,unsigned(G.bTestResult),vOffset,hGeom->vb_stride);
            }
#endif
			Fvector	gp		;
					gp.mad	(G.position,dir,G.radius*scale);
			FillSprite		(pv,G.position,G.radius,clr);
		}
		int vCount				= int(pv-pvs);
		RCache.Vertex.Unlock	(vCount,hGeom->vb_stride);
		if (vCount) {
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
            native_frame.sprites+=vCount/4;++native_frame.batches;
#endif
			RCache.set_Shader		(T);
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
            if (Device.dwFrame%60==59) {
                DWORD blend,src,dst,zwrite,zfunc,atest,aref,mag,min,mip,half_pixel,mip_bias,anisotropy;
                HW.pDevice->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend);
                HW.pDevice->GetRenderState(D3DRS_SRCBLEND,&src);HW.pDevice->GetRenderState(D3DRS_DESTBLEND,&dst);
                HW.pDevice->GetRenderState(D3DRS_ZWRITEENABLE,&zwrite);HW.pDevice->GetRenderState(D3DRS_ZFUNC,&zfunc);
                HW.pDevice->GetRenderState(D3DRS_ALPHATESTENABLE,&atest);HW.pDevice->GetRenderState(D3DRS_ALPHAREF,&aref);
                HW.pDevice->GetSamplerState(0,D3DSAMP_MAGFILTER,&mag);HW.pDevice->GetSamplerState(0,D3DSAMP_MINFILTER,&min);
                HW.pDevice->GetSamplerState(0,D3DSAMP_MIPFILTER,&mip);
                HW.pDevice->GetRenderState(D3DRS_HALFPIXELOFFSET,&half_pixel);
                HW.pDevice->GetSamplerState(0,D3DSAMP_MIPMAPLODBIAS,&mip_bias);
                HW.pDevice->GetSamplerState(0,D3DSAMP_MAXANISOTROPY,&anisotropy);
                const STextureList& textures=*T->E[0]->passes[0]->T;R_ASSERT(textures.size()==1 && textures[0].first==0);
                IDirect3DBaseTexture9* actual=NULL;HW.pDevice->GetTexture(0,&actual);
                const bool texture_match=actual==textures[0].second->pSurface;_RELEASE(actual);R_ASSERT(texture_match);
                Msg("R1_ORIGINAL_GLOW_GPU frame=%u offset=%u vertices=%u texture_match=%u blend=%u src=%u dst=%u zwrite=%u zfunc=%u atest=%u aref=%u mag=%u min=%u mip=%u half_pixel=%u mip_bias_bits=%08x anisotropy=%u",
                    Device.dwFrame,vOffset,vCount,unsigned(texture_match),blend,src,dst,zwrite,zfunc,atest,aref,mag,min,mip,half_pixel,mip_bias,anisotropy);
            }
#endif
			RCache.set_Geometry		(hGeom);
			RCache.Render			(D3DPT_TRIANGLELIST,vOffset,0,vCount,0,vCount/2);
		}
	}
	Selected.clear_not_free			();
}

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
bool CGlowManager::NativeVerifyLoaded(unsigned sectors,u32* output)
{
    if (!output || Glows.size()!=native_shader_ids.size() || !hGeom) return false;
    u32 hash=2166136261u;
    for (unsigned i=0;i<Glows.size();++i) {
        CGlow* glow=static_cast<CGlow*>(Glows[i]._get());
        if (!glow->get_active() || !glow->spatial.node_ptr || glow->shader!=xr_r1_static_assets().getShader(native_shader_ids[i])) return false;
        const float values[4]={glow->position.x,glow->position.y,glow->position.z,glow->radius};
        for (unsigned j=0;j<4;++j) {
            u32 bits;CopyMemory(&bits,values+j,4);
            for (unsigned k=0;k<4;++k) { hash=(hash^u8(bits))*16777619u;bits>>=8; }
        }
        hash=(hash^u8(native_shader_ids[i]))*16777619u;hash=(hash^u8(native_shader_ids[i]>>8))*16777619u;
        glow->spatial_updatesector();unsigned sector=0;
        while (sector<sectors && xr_r1_static_assets().Sectors[sector]!=glow->spatial.sector) ++sector;
        Msg("R1_ORIGINAL_GLOW_ASSOCIATION glow=%u shader=%u sector=%u",i,native_shader_ids[i],sector);
    }
    *output=hash;return true;
}
#endif
