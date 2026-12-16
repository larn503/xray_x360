// FProgressive.cpp: implementation of the FProgressive class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#ifdef _XBOX
#if defined(_XBOX) && RENDER==R_R1
#include "../xrRender_R1/level_vertex_binding_xbox.h"
#include "../xrRender_R1/cell_geometry_binding_xbox.h"
#endif
#else
#if defined(_XBOX) && RENDER==R_R1
#include "../xrRender_R1/level_vertex_binding_xbox.h"
#endif
#endif
#pragma hdrstop

#include "../fmesh.h"
#include "FProgressive.h"
#ifdef _XBOX
#include "ogf_swi_le.h"
#include "../xrRender_R1/level_index_binding_xbox.h"
#endif

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

FProgressive::FProgressive	() : Fvisual()
{
	xSWI			= 0;
	last_lod		= 0;
}

FProgressive::~FProgressive	()
{

}

void FProgressive::Release	()
{
	Fvisual::Release();
	xr_free			(nSWI.sw);
	if (xSWI)		{
		xr_free			(xSWI->sw);
		xr_delete		(xSWI);
	}
}

void FProgressive::Load		(const char* N, IReader *data, u32 dwFlags)
{
	Fvisual::Load	(N,data,dwFlags);

	// normal SWI
    IReader* lod_reader=data->open_chunk(OGF_SWIDATA);
#ifdef _XBOX
    if (!lod_reader) { FATAL("Missing progressive slide-window chunk");return; }
#endif
	destructor<IReader> lods(lod_reader);
#ifdef _XBOX
    const u8* bytes=static_cast<const u8*>(lods().pointer());
    unsigned count=0;
    if (!xr_ogf_swi_validate_le(bytes,lods().length(),vCount,iCount,&count)) {
        FATAL("Invalid PC progressive slide-window bounds");return;
    }
    xr_level_index_view view;
    const BYTE* indices=view.open(p_rm_Indices,iBase,iCount);
    if (!indices) {
        FATAL("Cannot validate progressive index data");return;
    }
    const bool valid=xr_ogf_swi_validate_le(bytes,lods().length(),vCount,iCount,&count,
        indices,iCount*2);
    const bool unlocked=view.close();
    if (!valid || !unlocked) { FATAL("Invalid progressive window vertex indices");return; }
    VERIFY(NULL==nSWI.sw);
    for (unsigned i=0;i<4;++i) nSWI.reserved[i]=xr_read_le32(bytes+4*i);
    nSWI.count=count;nSWI.sw=xr_alloc<FSlideWindow>(count);
    for (unsigned i=0;i<count;++i) {
        xr_swi_window_fields record;xr_ogf_swi_window_le(bytes,lods().length(),i,&record);
        nSWI.sw[i].offset=record.offset;nSWI.sw[i].num_tris=record.triangles;nSWI.sw[i].num_verts=record.vertices;
    }
#else
    nSWI.reserved[0]	= lods().r_u32();	// reserved 16 bytes
    nSWI.reserved[1]	= lods().r_u32();
    nSWI.reserved[2]	= lods().r_u32();
    nSWI.reserved[3]	= lods().r_u32();
    nSWI.count			= lods().r_u32();
	VERIFY				(NULL==nSWI.sw);
    nSWI.sw				= xr_alloc<FSlideWindow>(nSWI.count);
	lods().r			(nSWI.sw,nSWI.count*sizeof(FSlideWindow));
#endif

	// fast
#if RENDER==R_R2
	if (m_fast)			{
		destructor<IReader>	geomdef	(data->open_chunk		(OGF_FASTPATH));
		destructor<IReader>	def		(geomdef().open_chunk	(OGF_SWIDATA));

		xSWI				= xr_new<FSlideWindowItem>();
		xSWI->reserved[0]	= def().r_u32();	// reserved 16 bytes
		xSWI->reserved[1]	= def().r_u32();
		xSWI->reserved[2]	= def().r_u32();
		xSWI->reserved[3]	= def().r_u32();
		xSWI->count			= def().r_u32();
		VERIFY				(NULL==xSWI->sw);
		xSWI->sw			= xr_alloc<FSlideWindow>(xSWI->count);
		def().r				(xSWI->sw,xSWI->count*sizeof(FSlideWindow));
	}
#endif
}

void FProgressive::Render	(float LOD)
{
#ifdef _XBOX
#if RENDER==R_R2
	if (m_fast && RImplementation.phase==CRender::PHASE_SMAP)
	{
		int lod_id			= iFloor((1.f-clampr(LOD,0.f,1.f))*float(xSWI->count-1)+0.5f);
		VERIFY				(lod_id>=0 && lod_id<int(xSWI->count));
		FSlideWindow& SW	= xSWI->sw[lod_id];
		RCache.set_Geometry	(m_fast->rm_geom);
		RCache.Render		(D3DPT_TRIANGLELIST,m_fast->vBase,0,SW.num_verts,m_fast->iBase+SW.offset,SW.num_tris);
		RCache.stat.r.s_static.add	(SW.num_verts);
	} else {
		int lod_id		= last_lod;
		if (LOD>=0.f){
			clamp			(LOD,0.f,1.f);
			lod_id			= iFloor((1.f-LOD)*float(nSWI.count-1)+0.5f);
			last_lod		= lod_id;
		}
		VERIFY				(lod_id>=0 && lod_id<int(nSWI.count));
		FSlideWindow& SW	= nSWI.sw[lod_id];
		RCache.set_Geometry	(rm_geom);
		RCache.Render		(D3DPT_TRIANGLELIST,vBase,0,SW.num_verts,iBase+SW.offset,SW.num_tris);
		RCache.stat.r.s_static.add	(SW.num_verts);
	}
#else
	int lod_id		= last_lod;
	if (LOD>=0.f){
		clamp		(LOD,0.f,1.f);
		lod_id		= iFloor((1.f-LOD)*float(nSWI.count-1)+0.5f);
		last_lod	= lod_id;
	}
	VERIFY						(lod_id>=0 && lod_id<int(nSWI.count));
	FSlideWindow& SW			= nSWI.sw[lod_id];
	#if defined(_XBOX) && RENDER==R_R1
    u32 base=vBase, indexBase=iBase;
    if (xr_cell_geometry_xbox.draw && xr_cell_geometry_xbox.draw(this,&*rm_geom,SW.offset/3,SW.num_tris)) return;
    if (!xr_set_level_geometry_xbox(rm_geom,vBase,vCount,base,iBase,iCount,indexBase)) {
        FATAL("R1 streamed geometry upload failed");
        return;
    }
    RCache.Render(D3DPT_TRIANGLELIST,base,0,SW.num_verts,indexBase+SW.offset,SW.num_tris);
#else
    RCache.set_Geometry			(rm_geom);
	RCache.Render				(D3DPT_TRIANGLELIST,vBase,0,SW.num_verts,iBase+SW.offset,SW.num_tris);
#endif
	RCache.stat.r.s_static.add	(SW.num_verts);
#endif
#else
#if RENDER==R_R2
	if (m_fast && RImplementation.phase==CRender::PHASE_SMAP)
	{
		int lod_id			= iFloor((1.f-clampr(LOD,0.f,1.f))*float(xSWI->count-1)+0.5f);
		VERIFY				(lod_id>=0 && lod_id<int(xSWI->count));
		FSlideWindow& SW	= xSWI->sw[lod_id];
		RCache.set_Geometry	(m_fast->rm_geom);
		RCache.Render		(D3DPT_TRIANGLELIST,m_fast->vBase,0,SW.num_verts,m_fast->iBase+SW.offset,SW.num_tris);
		RCache.stat.r.s_static.add	(SW.num_verts);
	} else {
		int lod_id		= last_lod;
		if (LOD>=0.f){
			clamp			(LOD,0.f,1.f);
			lod_id			= iFloor((1.f-LOD)*float(nSWI.count-1)+0.5f);
			last_lod		= lod_id;
		}
		VERIFY				(lod_id>=0 && lod_id<int(nSWI.count));
		FSlideWindow& SW	= nSWI.sw[lod_id];
		RCache.set_Geometry	(rm_geom);
		RCache.Render		(D3DPT_TRIANGLELIST,vBase,0,SW.num_verts,iBase+SW.offset,SW.num_tris);
		RCache.stat.r.s_static.add	(SW.num_verts);
	}
#else
	int lod_id		= last_lod;
	if (LOD>=0.f){
		clamp		(LOD,0.f,1.f);
		lod_id		= iFloor((1.f-LOD)*float(nSWI.count-1)+0.5f);
		last_lod	= lod_id;
	}
	VERIFY						(lod_id>=0 && lod_id<int(nSWI.count));
	FSlideWindow& SW			= nSWI.sw[lod_id];
	#if defined(_XBOX) && RENDER==R_R1
    u32 base=vBase, indexBase=iBase;
    if (!xr_set_level_geometry_xbox(rm_geom,vBase,vCount,base,iBase,iCount,indexBase)) {
        FATAL("R1 streamed geometry upload failed");
        return;
    }
    RCache.Render(D3DPT_TRIANGLELIST,base,0,SW.num_verts,indexBase+SW.offset,SW.num_tris);
#else
    RCache.set_Geometry			(rm_geom);
	RCache.Render				(D3DPT_TRIANGLELIST,vBase,0,SW.num_verts,iBase+SW.offset,SW.num_tris);
#endif
	RCache.stat.r.s_static.add	(SW.num_verts);
#endif
#endif
}

#define PCOPY(a)	a = pFrom->a
void	FProgressive::Copy	(IRender_Visual *pSrc)
{
	Fvisual::Copy	(pSrc);
	FProgressive	*pFrom = (FProgressive *)pSrc;
	PCOPY			(nSWI);
	PCOPY			(xSWI);
}
