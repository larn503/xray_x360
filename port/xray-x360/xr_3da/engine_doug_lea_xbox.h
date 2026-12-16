#ifndef XR_ENGINE_DOUG_LEA_XBOX_H
#define XR_ENGINE_DOUG_LEA_XBOX_H
#ifndef _XBOX
#error This allocator domain is Xbox-only
#endif
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void* xr_engine_dlmalloc(size_t);
void xr_engine_dlfree(void*);
void* xr_engine_dlcalloc(size_t,size_t);
void* xr_engine_dlrealloc(void*,size_t);
void* xr_engine_dlmemalign(size_t,size_t);
size_t xr_engine_dlmalloc_footprint(void);
size_t xr_engine_dlmalloc_used_bytes(void);
size_t xr_engine_dlmalloc_xbox_vm_quantum(void);
int xr_engine_dlmalloc_trim(size_t);
#ifdef __cplusplus
}
#endif
#endif
