// Native R1 counterpart; ordinary Windows source stays unchanged.
#ifndef _XBOX
#error Native R1 source requires the Xbox build
#endif
#include "stdafx.h"
#include "../fmesh.h"
#include "flod.h"

#include "ogf_tree_lod_le.h"
#include "../xrRender_R1/r1_ff_vertex.h"

static bool xr_lod_finite(float value)
{
    unsigned bits;memcpy(&bits,&value,4);return (bits&0x7F800000u)!=0x7F800000u;
}

struct _hw 
{
	Fvector		p0		;
	Fvector		p1		;
	Fvector		n0		;
	Fvector		n1		;
	u32			sun_af	;
	Fvector2	t0		;
	Fvector2	t1		;
	u32			rgbh0	;
	u32			rgbh1	;
};
static D3DVERTEXELEMENT9 dwDecl[]	=
{
	{ 0, 0,  D3DDECLTYPE_FLOAT3,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_POSITION,	0 },	// pos-0
	{ 0, 12, D3DDECLTYPE_FLOAT3,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_POSITION,	1 },	// pos-1
	{ 0, 24, D3DDECLTYPE_FLOAT3,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_NORMAL,	0 },	// nrm-0
	{ 0, 36, D3DDECLTYPE_FLOAT3,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_NORMAL,	1 },	// nrm-1
	{ 0, 48, D3DDECLTYPE_D3DCOLOR,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_COLOR,		0 },	// factors
	{ 0, 52, D3DDECLTYPE_FLOAT2,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_TEXCOORD,	0 },	// uv
	{ 0, 60, D3DDECLTYPE_FLOAT2,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_TEXCOORD,	1 },	// uv
	{ 0, 68, D3DDECLTYPE_D3DCOLOR,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_TEXCOORD,	2 },	// rgbh-0
	{ 0, 72, D3DDECLTYPE_D3DCOLOR,	D3DDECLMETHOD_DEFAULT, 	D3DDECLUSAGE_TEXCOORD,	3 },	// rgbh-1
	D3DDECL_END()
};

void FLOD::Load			(LPCSTR N, IReader *data, u32 dwFlags)
{
	inherited::Load		(N,data,dwFlags);

// XR_TREE_LOD_BEGIN lod_decode

    xr_ogf_lod_fields lod;
    if(!data || !xr_ogf_read_lod_le(*data,&lod)){
        FATAL("R1 LOD invalid LODDEF2 size/finite fields");return;
    }
// XR_TREE_LOD_END lod_decode
	for (int f=0; f<8; f++)
	{
// XR_TREE_LOD_BEGIN lod_vertices

        for(unsigned i=0;i<4;++i){
            const xr_ogf_lod_vertex_fields& source=lod.vertices[f*4+i];
            _vertex& vertex=facets[f].v[i];
            vertex.v.set(source.position[0],source.position[1],source.position[2]);
            vertex.t.set(source.uv[0],source.uv[1]);
            vertex.c_rgb_hemi=source.color;vertex.c_sun=source.sun;
        }
// XR_TREE_LOD_END lod_vertices
		_vertex* v				= facets[f].v;

		Fvector					N,T;
		N.set					(0,0,0);
		T.mknormal				(v[0].v,v[1].v,v[2].v);	N.add	(T);
		T.mknormal				(v[1].v,v[2].v,v[3].v);	N.add	(T);
		T.mknormal				(v[2].v,v[3].v,v[0].v);	N.add	(T);
		T.mknormal				(v[3].v,v[0].v,v[1].v);	N.add	(T);
		N.div					(4.f);
        const float magnitude=N.square_magnitude();
        if(!xr_lod_finite(N.x)||!xr_lod_finite(N.y)||!xr_lod_finite(N.z)||
           !xr_lod_finite(magnitude)||!(magnitude>flt_zero)){
            FATAL("R1 LOD invalid/degenerate facet normal");return;
        }
		facets[f].N.normalize	(N);
		facets[f].N.invert		();
	}

    // Check the original correction's domain before division/asin/sqrt.
    Fvector bounds;vis.box.getradius(bounds);
    const float radius=vis.sphere.R;
    if(!xr_lod_finite(bounds.x)||!xr_lod_finite(bounds.y)||!xr_lod_finite(bounds.z)||
       !xr_lod_finite(radius)||radius<0.f||bounds.x<0.f||bounds.y<0.f||bounds.z<0.f){
        FATAL("R1 LOD invalid bounds/radius");return;
    }
    if (radius>0.f) {
        std::sort(&bounds.x,&bounds.x+3);
        const float ratio=bounds.y/radius,square=radius*radius-bounds.y*bounds.y;
        if(!xr_lod_finite(ratio)||ratio<0.f||ratio>1.f||!xr_lod_finite(square)||square<0.f){
            FATAL("R1 LOD correction domain invalid");return;
        }
    }
	// VS
	geom.create			(dwDecl, RCache.Vertex.Buffer(), RCache.QuadIB);
    geom->vertex_space_xbox=xr_r1_ff_vertex::object_position;

    // Original zero-radius placeholders have no projected screen area.
    // Keep the compiled visual and its links, with a finite zero selection term.
    if (radius==0.f) {
        lod_factor=0.f;
        Msg("XBOX_R1_LOD_ZERO_RADIUS center=%.9g,%.9g,%.9g",vis.sphere.P.x,vis.sphere.P.y,vis.sphere.P.z);
        return;
    }
	// lod correction
	Fvector3			S;
	vis.box.getradius	(S);
	float r 			= vis.sphere.R;
	std::sort			(&S.x,&S.x+3);
	float a				= S.y;
	float Sf			= 4.f*(0.5f*(r*r*asin(a/r)+a*_sqrt(r*r-a*a)));
	float Ss			= M_PI*r*r;
	lod_factor			= Sf/Ss;
    if(!xr_lod_finite(Sf)||!xr_lod_finite(Ss)||!(Ss>0.f)||!xr_lod_finite(lod_factor)){FATAL("R1 LOD nonfinite correction");return;}
}
void FLOD::Copy			(IRender_Visual *pFrom	)
{
	inherited::Copy		(pFrom);

	FLOD* F				= (FLOD*)pFrom;
	geom				= F->geom		;
	lod_factor			= F->lod_factor	;
	CopyMemory		(facets,F->facets,sizeof(facets));
}
void FLOD::Render		(float LOD)
{
	/*
	Fvector				Ldir;
	Ldir.sub			(vis.sphere.P,Device.vCameraPosition);
	Ldir.normalize		();

	int					best_id		= 0;
	float				best_dot	= Ldir.dotproduct(facets[0].N);
	float				dot;

	dot	= Ldir.dotproduct	(facets[1].N); if (dot>best_dot) { best_id=1; best_dot=dot; }
	dot	= Ldir.dotproduct	(facets[2].N); if (dot>best_dot) { best_id=2; best_dot=dot; }
	dot	= Ldir.dotproduct	(facets[3].N); if (dot>best_dot) { best_id=3; best_dot=dot; }
	dot	= Ldir.dotproduct	(facets[4].N); if (dot>best_dot) { best_id=4; best_dot=dot; }
	dot	= Ldir.dotproduct	(facets[5].N); if (dot>best_dot) { best_id=5; best_dot=dot; }
	dot	= Ldir.dotproduct	(facets[6].N); if (dot>best_dot) { best_id=6; best_dot=dot; }
	dot	= Ldir.dotproduct	(facets[7].N); if (dot>best_dot) { best_id=7; best_dot=dot; }

#pragma todo("Smooth transitions")
#pragma todo("5-coloring")

	// Fill VB
	_face&		F					= facets[best_id];
	u32			vOffset				= 0;
	_hw*		V					= (_hw*) RCache.Vertex.Lock(4,geom->vb_stride,vOffset);
	V[0].set	(F.v[0].v,F.N,F.v[0].c_rgb_hemi,F.v[0].t.x,F.v[0].t.y);
	V[1].set	(F.v[1].v,F.N,F.v[1].c_rgb_hemi,F.v[1].t.x,F.v[1].t.y);
	V[2].set	(F.v[2].v,F.N,F.v[2].c_rgb_hemi,F.v[2].t.x,F.v[2].t.y);
	V[3].set	(F.v[3].v,F.N,F.v[3].c_rgb_hemi,F.v[3].t.x,F.v[3].t.y);
	RCache.Vertex.Unlock			(4,geom->vb_stride);

	// Draw IT
	RCache.set_Geometry		(geom);
	RCache.Render			(D3DPT_TRIANGLEFAN,vOffset,2);
	*/
}
