#include "stdafx.h"
#pragma hdrstop
#include "detailmodel.h"
#ifdef _XBOX
#include "../detail_model_le.h"
#include "../../xbox360/runtime/render/detail_index_transfer_xbox.h"
#endif

CDetail::~CDetail()
{
}

void CDetail::Unload	()
{
	if (vertices)		{ xr_free(vertices);	vertices=0; }
	if (indices)		{ xr_free(indices);		indices=0;	}
	shader.destroy		();
}

void CDetail::transfer	(Fmatrix& mXform, fvfVertexOut* vDest, u32 C, u16* iDest, u32 iOffset)
{
	// Transfer vertices
	{
		CDetail::fvfVertexIn	*srcIt = vertices, *srcEnd = vertices+number_vertices;
		CDetail::fvfVertexOut	*dstIt = vDest;
		for	(; srcIt!=srcEnd; srcIt++, dstIt++)
		{
			mXform.transform_tiny	(dstIt->P,srcIt->P);
			dstIt->C	= C;
			dstIt->u	= srcIt->u;
			dstIt->v	= srcIt->v;
		}
	}
	
#ifndef _XBOX
	// Transfer indices (in 32bit lines)
#endif
	VERIFY	(iOffset<65535);
#ifdef _XBOX
    transfer_detail_indices(indices, iDest, number_indices, iOffset);
#else
	{
		u32	item	= (iOffset<<16) | iOffset;
		u32	count	= number_indices/2;
		LPDWORD	sit		= LPDWORD(indices);
		LPDWORD	send	= sit+count;
		LPDWORD	dit		= LPDWORD(iDest);
		for		(; sit!=send; dit++,sit++)	*dit=*sit+item;
		if		(number_indices&1)	
			iDest[number_indices-1]=u16(indices[number_indices-1]+u16(iOffset));
	}
#endif
}

void CDetail::transfer	(Fmatrix& mXform, fvfVertexOut* vDest, u32 C, u16* iDest, u32 iOffset, float du, float dv)
{
	// Transfer vertices
	{
		CDetail::fvfVertexIn	*srcIt = vertices, *srcEnd = vertices+number_vertices;
		CDetail::fvfVertexOut	*dstIt = vDest;
		for	(; srcIt!=srcEnd; srcIt++, dstIt++)
		{
			mXform.transform_tiny	(dstIt->P,srcIt->P);
			dstIt->C	= C;
			dstIt->u	= srcIt->u+du;
			dstIt->v	= srcIt->v+dv;
		}
	}
	
#ifndef _XBOX
	// Transfer indices (in 32bit lines)
#endif
	VERIFY	(iOffset<65535);
#ifdef _XBOX
    transfer_detail_indices(indices, iDest, number_indices, iOffset);
#else
	{
		u32	item	= (iOffset<<16) | iOffset;
		u32	count	= number_indices/2;
		LPDWORD	sit		= LPDWORD(indices);
		LPDWORD	send	= sit+count;
		LPDWORD	dit		= LPDWORD(iDest);
		for		(; sit!=send; dit++,sit++)	*dit=*sit+item;
		if		(number_indices&1)	
			iDest[number_indices-1]=u16(indices[number_indices-1]+u16(iOffset));
	}
#endif
}

void CDetail::Load		(IReader* S)
{
#ifdef _XBOX
    typedef char vertex_size[(sizeof(fvfVertexIn)==20 && offsetof(fvfVertexIn,u)==12 && offsetof(fvfVertexIn,v)==16)?1:-1];
    xr_detail_model_le_info info;const char* reason=NULL;
    R_ASSERT3(xr_preflight_detail_model_le(S,&info,&reason),
        "Invalid native detail model",reason?reason:"unknown");
    const unsigned char* data=(const unsigned char*)S->pointer();
    shader.create(info.shader,info.texture);
    m_Flags.assign(info.flags);m_fMinScale=info.min_scale;m_fMaxScale=info.max_scale;
    number_vertices=info.vertices;number_indices=info.indices;
    vertices=xr_alloc<fvfVertexIn>(number_vertices);indices=xr_alloc<u16>(number_indices);
    for(u32 i=0;i<number_vertices;++i){
        const unsigned char* source=data+info.vertex_offset+i*20;
        vertices[i].P.set(xr_detail_float_le(source),xr_detail_float_le(source+4),xr_detail_float_le(source+8));
        vertices[i].u=xr_detail_float_le(source+12);vertices[i].v=xr_detail_float_le(source+16);
    }
    for(u32 i=0;i<number_indices;++i)indices[i]=xr_read_le16(data+info.index_offset+i*2);
    S->advance(info.total_bytes);
    Msg("XBOX_DETAIL_MODEL vertices=%u indices=%u bytes=%u shader=%s",number_vertices,number_indices,info.total_bytes,info.shader);
#else
	// Shader
	string256		fnT,fnS;
	S->r_stringZ	(fnS,sizeof(fnS));
	S->r_stringZ	(fnT,sizeof(fnT));
	shader.create	(fnS,	fnT);

	// Params
	m_Flags.assign	(S->r_u32	());
	m_fMinScale		= S->r_float();
	m_fMaxScale		= S->r_float();
	number_vertices	= S->r_u32	();
	number_indices	= S->r_u32	();
	R_ASSERT		(0==(number_indices%3));
	
	// Vertices                             
	u32				size_vertices		= number_vertices*sizeof(fvfVertexIn); 
	vertices		= xr_alloc<CDetail::fvfVertexIn>	(number_vertices);
	S->r			(vertices,size_vertices);
	
	// Indices
	u32				size_indices		= number_indices*sizeof(u16);
	indices			= xr_alloc<u16>						(number_indices);
	S->r			(indices,size_indices);
	
	// Validate indices
#ifdef DEBUG
	for (u32 idx = 0; idx<number_indices; idx++)
		R_ASSERT	(indices[idx]<(u16)number_vertices);
#endif
#endif // _XBOX

	// Calc BB & SphereRadius
	bv_bb.invalidate	();
	for (u32 i=0; i<number_vertices; i++)
		bv_bb.modify	(vertices[i].P);
	bv_bb.getsphere		(bv_sphere.P,bv_sphere.R);

#ifndef _EDITOR
	Optimize	();
#endif
}

#ifndef _EDITOR
#include "xrstripify.h"
#ifdef _XBOX
#include "NvTriStrip.h"
#endif

void CDetail::Optimize	()
{
	xr_vector<u16>		vec_indices,	vec_permute;
	const int			cache			= HW.Caps.geometry.dwVertexCache;

	// Stripify
	vec_indices.assign	(indices,indices+number_indices);
	vec_permute.resize	(number_vertices);
	int vt_old			= xrSimulate(vec_indices,cache);
#ifdef _XBOX
    // A cold cache must miss at least once for each referenced vertex. When
    // that bound is reached the original strict-improvement copy cannot run.
    bool bound_eligible=cache>0 && number_vertices>0 && number_vertices<=65536 &&
        !vec_indices.empty() && vec_indices.size()%3==0 && vt_old>=0;
    u32 unique_referenced=0;
    xr_vector<u8> referenced;
    if(bound_eligible){
        referenced.assign(number_vertices,0);
        for(u32 triangle=0;bound_eligible && triangle<vec_indices.size();triangle+=3){
            const u16 a=vec_indices[triangle],b=vec_indices[triangle+1],c=vec_indices[triangle+2];
            if(a==b || a==c || b==c){bound_eligible=false;break;}
            for(u32 corner=0;corner<3;++corner){
                const u16 index=vec_indices[triangle+corner];
                if(index>=number_vertices){bound_eligible=false;break;}
                if(!referenced[index]){referenced[index]=1;++unique_referenced;}
            }
        }
    }
    if(bound_eligible && u32(vt_old)==unique_referenced){
        // Preserve the same optimizer configuration side effects as xrStripify.
        SetCacheSize(cache);SetMinStripSize(0);SetListsOnly(true);
        Msg("XBOX_DETAIL_CACHE_OPTIMAL vertices=%u indices=%u cache=%d unique=%u misses=%d preserved=1",
            number_vertices,number_indices,cache,unique_referenced,vt_old);
        return;
    }
#endif

	xrStripify			(vec_indices,vec_permute,cache,0);
	int vt_new			= xrSimulate(vec_indices,cache);
	if (vt_new<vt_old)	
	{
		// Msg					("* DM: %d verts, %d indices, VT: %d/%d",number_vertices,number_indices,vt_old,vt_new);

		// Copy faces
		CopyMemory			(indices,&*vec_indices.begin(),vec_indices.size()*sizeof(u16));

		// Permute vertices
		xr_vector<fvfVertexIn>	verts;
		verts.assign			(vertices,vertices+number_vertices);
		for(u32 i=0; i<verts.size(); i++)
			vertices[i]=verts[vec_permute[i]];
	}
}
#endif
