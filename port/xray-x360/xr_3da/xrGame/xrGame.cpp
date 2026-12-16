////////////////////////////////////////////////////////////////////////////
//	Module 		: xrGame.cpp
//	Created 	: 07.01.2001
//  Modified 	: 27.05.2004
//	Author		: Aleksandr Maksimchuk and Oles' Shyshkovtsov
//	Description : Defines the entry point for the DLL application.
////////////////////////////////////////////////////////////////////////////

#include "stdafx.h"
#include "object_factory.h"
#include "ui/xrUIXmlParser.h"
#include "xr_level_controller.h"
#include "profiler.h"

#ifdef _XBOX
#include "../native_modules_xbox.h"
#else
#pragma comment(lib,"ode.lib")
#pragma comment(lib,"xr_3da.lib")
#endif

#if defined(NDEBUG) && _MSC_VER < 1600
namespace std {
	void terminate()
	{
		abort();
	}
}
#endif // #ifdef NDEBUG

extern "C" {
	DLL_API DLL_Pure*	__cdecl xrFactory_Create		(CLASS_ID clsid)
	{
		DLL_Pure			*object = object_factory().client_object(clsid);
#ifdef DEBUG
		if (!object)
			return			(0);
#endif
		object->CLS_ID		= clsid;
		return				(object);
	}

	DLL_API void		__cdecl	xrFactory_Destroy		(DLL_Pure* O)
	{
		xr_delete			(O);
	}
};

extern void CCC_RegisterCommands();

#ifdef _XBOX
extern void xr_game_time_initialize_xbox();
void xrGame_InitializeModule()
{
    xr_game_time_initialize_xbox();
    CCC_RegisterCommands();
    CCC_RegisterInput();
#ifdef DEBUG
    R_ASSERT2(!g_profiler, "Game profiler already initialized");
    g_profiler = xr_new<CProfiler>();
#endif
}
#ifdef DEBUG
void xrGame_DestroyProfiler()
{
    xr_delete(g_profiler);
}
#endif
#else
BOOL APIENTRY DllMain(HANDLE hModule, u32 ul_reason_for_call, LPVOID lpReserved)
{
	switch (ul_reason_for_call) {
		case DLL_PROCESS_ATTACH: {
			// register console commands
			CCC_RegisterCommands();
			// keyboard binding
			CCC_RegisterInput			();
#ifdef DEBUG
			g_profiler			= xr_new<CProfiler>();
#endif
			break;
		}

		case DLL_PROCESS_DETACH: {
			break;
		}
	}
    return								(TRUE);
}
#endif
