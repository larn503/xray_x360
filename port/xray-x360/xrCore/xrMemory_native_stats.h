#pragma once
#if !defined(_XBOX) || !defined(XRCORE_STATIC)
#error Native Core-owned accounting requires the actual static Xbox Core.
#endif

// Covers xrMemory PURE_ALLOC allocations, not arbitrary CRT/SDK/GPU/Lua heaps.
// POD state: zero initialization must precede all C++ static constructors.
struct xr_native_core_stats {
    u64 live_bytes,peak_bytes,live_blocks,peak_blocks;
    u32 errors;
};
inline bool xr_native_core_apply(xr_native_core_stats& state,u64 old_bytes,
    u64 new_bytes,bool had_before,bool has_after)
{
    const u64 limit=0xffffffffffffffffull;
    bool invalid=(!had_before&&old_bytes)||(!has_after&&new_bytes)||
        old_bytes>state.live_bytes||(had_before&&!state.live_blocks);
    u64 bytes=0,blocks=0;
    if(!invalid){
        bytes=state.live_bytes-old_bytes;blocks=state.live_blocks-(had_before?1:0);
        invalid=new_bytes>limit-bytes||(has_after&&blocks==limit);
    }
    if(invalid){if(state.errors!=0xffffffffu)++state.errors;return false;}
    state.live_bytes=bytes+new_bytes;state.live_blocks=blocks+(has_after?1:0);
    if(state.live_bytes>state.peak_bytes)state.peak_bytes=state.live_bytes;
    if(state.live_blocks>state.peak_blocks)state.peak_blocks=state.live_blocks;
    return true;
}
XRCORE_API void xr_native_core_memory_snapshot(xr_native_core_stats& out,bool reset_peaks=false);
