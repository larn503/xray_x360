// EngineAPI.cpp: implementation of the CEngineAPI class.
//
//////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "EngineAPI.h"
#include "xrXRC.h"
#ifdef _XBOX
#include "native_modules_xbox.h"
#include "Render.h"
// Specific static game state normally released by Windows DLL unloading.
extern void xr_input_bindings_destroy_xbox();
extern bool xr_particles_shutdown_xbox(LPCSTR& error);
extern void xr_game_time_destroy_xbox();
#endif

//////////////////////////////////////////////////////////////////////
// Construction/Destruction
//////////////////////////////////////////////////////////////////////

void __cdecl dummy		(void)	{
};
CEngineAPI::CEngineAPI	()
{
	hGame			= 0;
	hRender			= 0;
	hTuner			= 0;
	pCreate			= 0;
	pDestroy		= 0;
	tune_pause		= dummy	;
	tune_resume		= dummy	;
}

CEngineAPI::~CEngineAPI()
{
}
extern u32 renderer_value; //con cmd

void CEngineAPI::Initialize(void)
{
#ifdef _XBOX
    R_ASSERT2(!pCreate && !pDestroy, "Engine modules already initialized");
    R_ASSERT2(!strstr(Core.Params, "-tune"), "Intel vTune DLL is unsupported on Xbox 360");
    if (psDeviceFlags.test(rsR2)) Msg("R2 unavailable in native title; selecting static R1");
    psDeviceFlags.set(rsR2, FALSE);
    renderer_value = 0;
    tune_enabled = FALSE;
    Msg("Initializing static xrRender_R1 module");
    xrR1_InitializeModule();
    Msg("Initializing static xrGame module");
    xrGame_InitializeModule();
    pCreate = xrFactory_Create;
    pDestroy = xrFactory_Destroy;
#else
	//////////////////////////////////////////////////////////////////////////
	// render
	LPCSTR			r1_name	= "xrRender_R1.dll";
	LPCSTR			r2_name	= "xrRender_R2.dll";

#ifndef DEDICATED_SERVER
	if (psDeviceFlags.test(rsR2) )	{
		// try to initialize R2
		Log				("Loading DLL:",	r2_name);
		hRender			= LoadLibrary		(r2_name);
		if (0==hRender)	{
			// try to load R1
			Msg			("...Failed - incompatible hardware.");
		}
	}
#endif

	if (0==hRender)		{
		// try to load R1
		psDeviceFlags.set	(rsR2,FALSE);
		renderer_value		= 0; //con cmd

		Log				("Loading DLL:",	r1_name);
		hRender			= LoadLibrary		(r1_name);
		if (0==hRender)	R_CHK				(GetLastError());
		R_ASSERT		(hRender);
	}

	// game	
	{
		LPCSTR			g_name	= "xrGame.dll";
		Log				("Loading DLL:",g_name);
		hGame			= LoadLibrary	(g_name);
		if (0==hGame)	R_CHK			(GetLastError());
		R_ASSERT2		(hGame,"Game DLL raised exception during loading or there is no game DLL at all");
		pCreate			= (Factory_Create*)		GetProcAddress(hGame,"xrFactory_Create"		);	R_ASSERT(pCreate);
		pDestroy		= (Factory_Destroy*)	GetProcAddress(hGame,"xrFactory_Destroy"	);	R_ASSERT(pDestroy);
	}

	//////////////////////////////////////////////////////////////////////////
	// vTune
	tune_enabled		= FALSE;
	if (strstr(Core.Params,"-tune"))	{
		LPCSTR			g_name	= "vTuneAPI.dll";
		Log				("Loading DLL:",g_name);
		hTuner			= LoadLibrary	(g_name);
		if (0==hTuner)	R_CHK			(GetLastError());
		R_ASSERT2		(hTuner,"Intel vTune is not installed");
		tune_enabled	= TRUE;
		tune_pause		= (VTPause*)	GetProcAddress(hTuner,"VTPause"		);	R_ASSERT(tune_pause);
		tune_resume		= (VTResume*)	GetProcAddress(hTuner,"VTResume"	);	R_ASSERT(tune_resume);
	}
#endif
}

void CEngineAPI::Destroy	(void)
{
#ifdef _XBOX
#ifdef DEBUG
    if (pCreate) xrGame_DestroyProfiler();
#endif
    if (pCreate) xr_input_bindings_destroy_xbox();
    if (pCreate) {
        LPCSTR particle_error = "papi_shutdown";
        R_ASSERT3(xr_particles_shutdown_xbox(particle_error),
            "Native particle owners outlived Device teardown", particle_error);
        xr_game_time_destroy_xbox();
    }
    // Device/game owners must have already destroyed their actual resources.
    hGame = hRender = hTuner = 0;
    ::Render = NULL;
#else
	if (hGame)				{ FreeLibrary(hGame);	hGame	= 0; }
	if (hRender)			{ FreeLibrary(hRender); hRender = 0; }
#endif
	pCreate					= 0;
	pDestroy				= 0;
	Engine.Event._destroy	();
	XRC.r_clear_compact		();
}
