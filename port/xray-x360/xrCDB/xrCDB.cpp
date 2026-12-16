// xrCDB.cpp : Defines the entry point for the DLL application.
//

#include "stdafx.h"
#pragma hdrstop

#include "xrCDB.h"
#ifdef _XBOX
#include "xrCDB_owned_xbox.h"
#endif

using namespace CDB;
using namespace Opcode;

#ifdef _XBOX
// Statically linked into the title; retain the original DLL entry on Windows.
#else
BOOL APIENTRY DllMain( HANDLE hModule, 
					  u32  ul_reason_for_call, 
					  LPVOID lpReserved
					  )
{
    switch (ul_reason_for_call)
	{
	case DLL_PROCESS_ATTACH:
	case DLL_THREAD_ATTACH:
	case DLL_THREAD_DETACH:
	case DLL_PROCESS_DETACH:
		break;
    }
    return TRUE;
}

#endif
// Model building
MODEL::MODEL	()
#ifdef PROFILE_CRITICAL_SECTIONS
	:cs(MUTEX_PROFILE_ID(MODEL))
#endif // PROFILE_CRITICAL_SECTIONS
{
	tree		= 0;
	tris		= 0;
	tris_count	= 0;
	verts		= 0;
	verts_count	= 0;
	status		= S_INIT;
}
MODEL::~MODEL()
{
	syncronize	();		// maybe model still in building
	status		= S_INIT;
	xr_delete	(tree);
	xr_free		(tris);		tris_count = 0;
	xr_free		(verts);	verts_count= 0;
}

struct	BTHREAD_params
{
	MODEL*				M;
	Fvector*			V;
	int					Vcnt;
	TRI*				T;
	int					Tcnt;
	build_callback*		BC;
	void*				BCP;
};

void	MODEL::build_thread		(void *params)
{
	_initialize_cpu_thread		();
	FPU::m64r					();
	BTHREAD_params	P			= *( (BTHREAD_params*)params );
	P.M->cs.Enter				();
	P.M->build_internal			(P.V,P.Vcnt,P.T,P.Tcnt,P.BC,P.BCP);
	#ifdef _XBOX
	P.M->cs.Leave				();
	InterlockedExchange((volatile LONG*)&P.M->status, S_READY);
	#else
	P.M->status					= S_READY;
	P.M->cs.Leave				();
	#endif
	//Msg						("* xrCDB: cform build completed, memory usage: %d K",P.M->memory()/1024);
}

void	MODEL::build			(Fvector* V, int Vcnt, TRI* T, int Tcnt, build_callback* bc, void* bcp)
{
	R_ASSERT					(S_INIT == status);
    R_ASSERT					((Vcnt>=4)&&(Tcnt>=2));

	_initialize_cpu_thread		();
#ifdef _EDITOR    
	build_internal				(V,Vcnt,T,Tcnt,bc,bcp);
	#ifdef _XBOX
	InterlockedExchange((volatile LONG*)&status, S_READY);
	#endif
#else
	if(!strstr(Core.Params, "-mt_cdb"))
	{
		build_internal				(V,Vcnt,T,Tcnt,bc,bcp);
		#ifdef _XBOX
		InterlockedExchange((volatile LONG*)&status, S_READY);
		#endif
	}else
	{
		BTHREAD_params				P = { this, V, Vcnt, T, Tcnt, bc, bcp };
		thread_spawn				(build_thread,"CDB-construction",0,&P);
		#ifdef _XBOX
		while (S_INIT == InterlockedCompareExchange((volatile LONG*)&status, 0, 0)) Sleep(5);
		#else
		while						(S_INIT	== status)	Sleep	(5);
		#endif
	}
#endif
}

#ifdef _XBOX
namespace
{
	struct OwnedBuildCallback
	{
		build_callback* callback;
		void* context;
	};

	// This private entry identifies an explicit ownership transfer. All existing
	// build() callers retain copying semantics, including their custom callbacks.
	void __stdcall finish_owned_input(Fvector* v, int vc, TRI* t, int tc, void* context)
	{
		OwnedBuildCallback& request = *static_cast<OwnedBuildCallback*>(context);
		if (request.callback)
			request.callback(v, vc, t, tc, request.context);
	}
}

void CDB::build_owned(MODEL& model, Fvector*& vertices, int vertex_count,
	TRI*& triangles, int triangle_count, build_callback* callback, void* context)
{
	R_ASSERT(vertices && triangles);
	Fvector* owned_vertices = vertices;
	TRI* owned_triangles = triangles;
	vertices = NULL;
	triangles = NULL;
	OwnedBuildCallback request = {callback, context};
	// build() publishes S_BUILD only after the callback has returned.
	model.build(owned_vertices, vertex_count, owned_triangles, triangle_count,
		finish_owned_input, &request);
}
#endif

void	MODEL::build_internal	(Fvector* V, int Vcnt, TRI* T, int Tcnt, build_callback* bc, void* bcp)
{
#ifdef _XBOX
	if (bc == finish_owned_input)
	{
		verts_count = Vcnt;
		tris_count = Tcnt;
		verts = V;
		tris = T;
	}
	else
	{
#endif
	// verts
	verts_count	= Vcnt;
	verts		= xr_alloc<Fvector>	(verts_count);
	CopyMemory	(verts,V,verts_count*sizeof(Fvector));
	
	// tris
	tris_count	= Tcnt;
	tris		= xr_alloc<TRI>		(tris_count);
	CopyMemory	(tris,T,tris_count*sizeof(TRI));
#ifdef _XBOX
	}
#endif

	// callback
	if (bc)		bc	(verts,Vcnt,tris,Tcnt,bcp);

	// Release data pointers
	#ifdef _XBOX
	InterlockedExchange((volatile LONG*)&status, S_BUILD);
	#else
	status		= S_BUILD;
	#endif
	
#ifndef _XBOX
	// Allocate temporary "OPCODE" tris + convert tris to 'pointer' form
	u32*		temp_tris	= xr_alloc<u32>	(tris_count*3);
	if (0==temp_tris)	{
		xr_free		(verts);
		xr_free		(tris);
		return;
	}
	u32*		temp_ptr	= temp_tris;
	for (int i=0; i<tris_count; i++)
	{
		*temp_ptr++	= tris[i].verts[0];
		*temp_ptr++	= tris[i].verts[1];
		*temp_ptr++	= tris[i].verts[2];
	}
	
#endif
	// Build a non quantized no-leaf tree
	OPCODECREATE	OPCC;
	OPCC.NbTris		= tris_count;
	OPCC.NbVerts	= verts_count;
#ifdef _XBOX
	// The model owns these post-callback triangles until its tree is destroyed.
	C_ASSERT(offsetof(TRI, verts) == 0);
	OPCC.StaticWorld = bc == finish_owned_input;
	OPCC.Tris = reinterpret_cast<const udword*>(tris);
#else
	OPCC.Tris		= (unsigned*)temp_tris;
#endif
	OPCC.Verts		= (Point*)verts;
	OPCC.Rules		= SPLIT_COMPLETE | SPLIT_SPLATTERPOINTS | SPLIT_GEOMCENTER;
	OPCC.NoLeaf		= true;
	OPCC.Quantized	= false;
	// if (Memory.debug_mode) OPCC.KeepOriginal = true;

	tree			= xr_new<OPCODE_Model> ();
#ifdef _XBOX
	const bool built = tree->Build(OPCC, sizeof(TRI));
#else
	const bool built = tree->Build(OPCC);
	xr_free(temp_tris);
#endif
	if (!built) {
		xr_free(verts);
		xr_free(tris);
	}
	return;
}

u32 MODEL::memory	()
{
	if (S_BUILD==status)	{ Msg	("! xrCDB: model still isn't ready"); return 0; }
	u32 V					= verts_count*sizeof(Fvector);
	u32 T					= tris_count *sizeof(TRI);
	return tree->GetUsedBytes()+V+T+sizeof(*this)+sizeof(*tree);
}

// This is the constructor of a class that has been exported.
// see xrCDB.h for the class definition
COLLIDER::COLLIDER()
{ 
	ray_mode		= 0;
	box_mode		= 0;
	frustum_mode	= 0;
}

COLLIDER::~COLLIDER()
{
	r_free			();
}

RESULT& COLLIDER::r_add	()
{
	rd.push_back		(RESULT());
	return rd.back		();
}

void COLLIDER::r_free	()
{
#ifdef _XBOX
    rd.clear();xr_vector<RESULT> empty;rd.swap(empty);
#else
	rd.clear_and_free	();
#endif
}
