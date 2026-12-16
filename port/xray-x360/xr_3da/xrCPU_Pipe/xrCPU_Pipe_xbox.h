#ifndef XR_CPU_PIPE_XBOX_H
#define XR_CPU_PIPE_XBOX_H

#ifdef _XBOX
struct xrDispatchTable;
extern "C" void __cdecl xrBind_PSGP(xrDispatchTable* table, u32 features);
#endif

#endif
