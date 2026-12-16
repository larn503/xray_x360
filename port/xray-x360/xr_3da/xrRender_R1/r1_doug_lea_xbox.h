#ifndef XR_R1_DOUG_LEA_XBOX_H
#define XR_R1_DOUG_LEA_XBOX_H
#ifndef _XBOX
#error This allocator domain is Xbox-only
#endif
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
void* xr_r1_dlmalloc(size_t);
void xr_r1_dlfree(void*);
void* xr_r1_dlcalloc(size_t,size_t);
void* xr_r1_dlrealloc(void*,size_t);
void* xr_r1_dlmemalign(size_t,size_t);
size_t xr_r1_dlmalloc_footprint(void);
size_t xr_r1_dlmalloc_used_bytes(void);
size_t xr_r1_dlmalloc_xbox_vm_quantum(void);
int xr_r1_dlmalloc_trim(size_t);
#ifdef __cplusplus
}
#endif
#endif
