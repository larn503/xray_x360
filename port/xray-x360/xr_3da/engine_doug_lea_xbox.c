/* Preserve the original Engine DLL allocator domain in the native static image.
   The three upstream engine/game/renderer implementations are identical.
   Reuse the genuinely ported C body, with private public names and static arena. */
#ifndef _XBOX
#error This allocator domain is Xbox-only
#endif
#define dlmalloc xr_engine_dlmalloc
#define dlfree xr_engine_dlfree
#define dlcalloc xr_engine_dlcalloc
#define dlrealloc xr_engine_dlrealloc
#define dlmemalign xr_engine_dlmemalign
#define dlvalloc xr_engine_dlvalloc
#define dlpvalloc xr_engine_dlpvalloc
#define dlmallinfo xr_engine_dlmallinfo
#define dlmallopt xr_engine_dlmallopt
#define dlmalloc_trim xr_engine_dlmalloc_trim
#define dlmalloc_stats xr_engine_dlmalloc_stats
#define dlmalloc_usable_size xr_engine_dlmalloc_usable_size
#define dlmalloc_footprint xr_engine_dlmalloc_footprint
#define dlmalloc_max_footprint xr_engine_dlmalloc_max_footprint
#define dlindependent_calloc xr_engine_dlindependent_calloc
#define dlindependent_comalloc xr_engine_dlindependent_comalloc
#define dlmalloc_xbox_vm_quantum xr_engine_dlmalloc_xbox_vm_quantum
#include "xrGame/doug_lea_memory_allocator.c"

size_t xr_engine_dlmalloc_used_bytes(void)
{
    return dlmallinfo().uordblks;
}
