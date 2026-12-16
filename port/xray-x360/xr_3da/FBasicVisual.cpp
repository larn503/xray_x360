// IRender_Visual.cpp: implementation of the IRender_Visual class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#pragma hdrstop

#ifndef _EDITOR
    #include "render.h"
#endif    
#include "fbasicvisual.h"
#include "fmesh.h"
#ifdef _XBOX
#include "xrRender/ogf_header_le.h"
#include "xrRender_R1/static_scene_assets_xbox.h"
#endif

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

IRender_Mesh::~IRender_Mesh()		
{ 
	_RELEASE(p_rm_Vertices); 
	_RELEASE(p_rm_Indices);		
}

IRender_Visual::IRender_Visual		()
{
	Type				= 0;
	shader				= 0;
	vis.clear			();
}

IRender_Visual::~IRender_Visual		()
{
}

void IRender_Visual::Release		()
{
}

CStatTimer						tscreate;

void IRender_Visual::Load		(const char* N, IReader *data, u32 )
{
#ifdef DEBUG
	dbg_name	= N;
#endif

	// header
	VERIFY		(data);
	ogf_header	hdr;
#ifdef _XBOX
	xr_ogf_header_fields fields;
	const bool header_valid = xr_ogf_read_header_le(*data, &fields);
	if (header_valid) {
		hdr.format_version = fields.version;
		hdr.type = fields.type;
		hdr.shader_id = fields.shader;
		hdr.bb.min.set(fields.minimum[0], fields.minimum[1], fields.minimum[2]);
		hdr.bb.max.set(fields.maximum[0], fields.maximum[1], fields.maximum[2]);
		hdr.bs.c.set(fields.center[0], fields.center[1], fields.center[2]);
		hdr.bs.r = fields.radius;
	}
	if (header_valid)
#else
	if (data->r_chunk_safe(OGF_HEADER,&hdr,sizeof(hdr)))
#endif
	{
		R_ASSERT2			(hdr.format_version==xrOGF_FormatVersion, "Invalid visual version");
		Type				= hdr.type;
#ifdef XR_R1_STATIC_SCENE
		if (hdr.shader_id) shader = xr_r1_static_assets().getShader(hdr.shader_id);
#else
		if (hdr.shader_id)	shader	= ::Render->getShader	(hdr.shader_id);
#endif
		vis.box.set			(hdr.bb.min,hdr.bb.max	);
		vis.sphere.set		(hdr.bs.c,	hdr.bs.r	);
	} else {
		FATAL				("Invalid visual");
	}

	// Shader
	if (data->find_chunk(OGF_TEXTURE)) {
		string256		fnT,fnS;
		data->r_stringZ	(fnT,sizeof(fnT));
		data->r_stringZ	(fnS,sizeof(fnS));
		shader.create	(fnS,fnT);
	}

    // desc
#ifdef _EDITOR
    if (data->find_chunk(OGF_S_DESC)) 
	    desc.Load		(*data);
#endif
}

#define PCOPY(a)	a = pFrom->a
void	IRender_Visual::Copy(IRender_Visual *pFrom)
{
	PCOPY(Type);
	PCOPY(shader);
	PCOPY(vis);
#ifdef _EDITOR
	PCOPY(desc);
#endif
#ifdef DEBUG
	PCOPY(dbg_name);
#endif
}
