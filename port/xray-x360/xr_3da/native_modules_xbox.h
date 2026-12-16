#pragma once

#ifdef _XBOX
// Real statically linked equivalents of the original DLL attach operations.
void xrR1_InitializeModule();
void xrGame_InitializeModule();
#ifdef DEBUG
void xrGame_DestroyProfiler();
#endif
extern "C" {
    DLL_Pure* __cdecl xrFactory_Create(CLASS_ID clsid);
    void __cdecl xrFactory_Destroy(DLL_Pure* object);
}
#endif
