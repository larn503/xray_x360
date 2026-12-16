// xrRender_R1.cpp : Defines the entry point for the DLL application.
//

#include "stdafx.h"
#include "..\xrRender\xrRender_console.h"

#ifdef _XBOX
#include "../native_modules_xbox.h"
#else
#pragma comment(lib,"xr_3DA")
#endif

#ifdef _XBOX
void xrR1_InitializeModule()
{
    R_ASSERT2(!::Render, "Renderer module already bound");
    ::Render = &RImplementation;
    xrRender_initconsole();
}
#else
BOOL APIENTRY DllMain( HANDLE hModule, 
                       DWORD  ul_reason_for_call, 
                       LPVOID lpReserved
					 )
{
	switch (ul_reason_for_call)
	{
	case DLL_PROCESS_ATTACH:
		::Render							= &RImplementation;
		xrRender_initconsole				();
		break;
	case DLL_THREAD_ATTACH:
	case DLL_THREAD_DETACH:
	case DLL_PROCESS_DETACH:
		break;
	}
    return TRUE;
}
#endif
