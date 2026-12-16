// FHierrarhyVisual.cpp: implementation of the FHierrarhyVisual class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#pragma hdrstop

#include "FHierrarhyVisual.h"
#include "fmesh.h"
#ifdef _XBOX
#ifndef XR_R1_STATIC_SCENE
#include "xrRender/ogf_hierarchy_links_le.h"
#include "xrRender_R1/stdafx.h"
#endif
#endif
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
#include "xrRender/ogf_children_le.h"
#include "xrRender_R1/static_scene_assets_xbox.h"
#endif
#ifndef _EDITOR
 #include "render.h"
#endif

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

FHierrarhyVisual::FHierrarhyVisual()  : IRender_Visual()
{
	bDontDelete	= FALSE;
}

FHierrarhyVisual::~FHierrarhyVisual()
{
	if (!bDontDelete) {
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
        R_ASSERT2(children.empty(),"Native static hierarchy must borrow linked scene nodes");
#else
		for (u32 i=0; i<children.size(); i++)	
			::Render->model_Delete(children[i]);
#endif
	}
	children.clear();
}

void FHierrarhyVisual::Release()
{
	if (!bDontDelete) {
		for (u32 i=0; i<children.size(); i++)
			children[i]->Release();
	}
}

void FHierrarhyVisual::Load(const char* N, IReader *data, u32 dwFlags)
{
#ifdef _XBOX
#ifndef XR_R1_STATIC_SCENE
    const u32 saved=data->tell();BOOL compressed=FALSE;
    const u32 link_bytes=data->find_chunk(OGF_CHILDREN_L,&compressed);
    xr_ogf_hierarchy_link_view native_links={NULL,0};
    const bool valid_links=!link_bytes||(!compressed&&xr_ogf_hierarchy_links_le(data->pointer(),link_bytes,u32(RImplementation.Visuals.size()),native_links));
    data->seek(saved);
    R_ASSERT2(valid_links,"Invalid native hierarchy child references");
#endif
#endif
	IRender_Visual::Load(N,data,dwFlags);
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
    IReader* links=data->open_chunk(OGF_CHILDREN_L);
    unsigned count=0;
    xrR1StaticAssets& assets=xr_r1_static_assets();
    const bool valid=links && xr_ogf_children_validate_le(static_cast<const u8*>(links->pointer()),
        links->length(),assets.Visuals.size(),&count);
    if (!valid) {
        if (links) links->close();
        FATAL("Invalid or unsupported native static hierarchy links");return;
    }
    const u8* bytes=static_cast<const u8*>(links->pointer());
    children.resize(count);
    for (unsigned i=0;i<count;++i) children[i]=assets.getVisual(xr_read_le32(bytes+4+4*i));
    bDontDelete=TRUE;links->close();
#else
	if (data->find_chunk(OGF_CHILDREN_L)) 
	{
		// From Link
#ifdef _XBOX
        u32 cnt=native_links.count;data->advance(4);
#else
		u32 cnt = data->r_u32		();
#endif
		children.resize				(cnt);
		for (u32 i=0; i<cnt; i++)	{
#ifdef _EDITOR
			THROW;
#else
#ifdef _XBOX
            u32 ID=xr_ogf_hierarchy_link_id(native_links,i);data->advance(4);
#else
			u32 ID	= data->r_u32();
#endif
			children[i]	= ::Render->getVisual(ID);
#endif
		}
		bDontDelete = TRUE;
	}
	else
	{	
    	if (data->find_chunk(OGF_CHILDREN))
		{
			// From stream
            IReader* OBJ = data->open_chunk(OGF_CHILDREN);
            if (OBJ){
                IReader* O = OBJ->open_chunk(0);
                for (int count=1; O; count++) {
					string_path			name_load,short_name,num;
					strcpy_s				(short_name,N);
					if (strext(short_name)) *strext(short_name)=0;
					strconcat			(sizeof(name_load),name_load,short_name,":",itoa(count,num,10));
					children.push_back	(::Render->model_CreateChild(name_load,O));
                    O->close			();
                    O = OBJ->open_chunk	(count);
                }
                OBJ->close();
            }
			bDontDelete = FALSE;
        }
		else
		{
			FATAL		("Invalid visual");
    	}
	}
#endif
}

void	FHierrarhyVisual::Copy(IRender_Visual *pSrc)
{
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
    // Copying game-owned embedded models is outside this linked level owner.
    FATAL("Native static hierarchy model duplication is unsupported");
#else
	IRender_Visual::Copy	(pSrc);

	FHierrarhyVisual	*pFrom = (FHierrarhyVisual *)pSrc;

	children.clear	();
	children.reserve(pFrom->children.size());
	for (u32 i=0; i<pFrom->children.size(); i++) {
		IRender_Visual *p = ::Render->model_Duplicate	(pFrom->children[i]);
		children.push_back(p);
	}
	bDontDelete = FALSE;
#endif
}
