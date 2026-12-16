/* Preserve the original R1 DLL allocator domain in the native static image.
   The three upstream engine/game/renderer implementations are identical.
   Reuse the genuinely ported C body, with private public names and static arena. */
#ifndef _XBOX
#error This allocator domain is Xbox-only
#endif
#define dlmalloc xr_r1_dlmalloc
#define dlfree xr_r1_dlfree
#define dlcalloc xr_r1_dlcalloc
#define dlrealloc xr_r1_dlrealloc
#define dlmemalign xr_r1_dlmemalign
#define dlvalloc xr_r1_dlvalloc
#define dlpvalloc xr_r1_dlpvalloc
#define dlmallinfo xr_r1_dlmallinfo
#define dlmallopt xr_r1_dlmallopt
#define dlmalloc_trim xr_r1_dlmalloc_trim
#define dlmalloc_stats xr_r1_dlmalloc_stats
#define dlmalloc_usable_size xr_r1_dlmalloc_usable_size
#define dlmalloc_footprint xr_r1_dlmalloc_footprint
#define dlmalloc_max_footprint xr_r1_dlmalloc_max_footprint
#define dlindependent_calloc xr_r1_dlindependent_calloc
#define dlindependent_comalloc xr_r1_dlindependent_comalloc
#define dlmalloc_xbox_vm_quantum xr_r1_dlmalloc_xbox_vm_quantum
#include "../xrGame/doug_lea_memory_allocator.c"

size_t xr_r1_dlmalloc_used_bytes(void)
{
    return dlmallinfo().uordblks;
}
