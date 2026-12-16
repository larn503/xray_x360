#pragma once

struct lua_State;

typedef struct LevelGcSliceStats {
    unsigned calls, started, resumed, completed, yielded, closed, replaced, foreign;
    unsigned inner_steps, pressure, peak_age, pending;
} LevelGcSliceStats;

#ifdef __cplusplus
extern "C" {
#endif
int xr_lua_gc_sliced(struct lua_State* vm, int data, unsigned __int64 budget, unsigned max_steps);
void xr_lua_gc_slice_closed(struct lua_State* vm);
void xr_lua_gc_slice_snapshot(LevelGcSliceStats* out);
int xr_lua_gc_slice_reset(void);
unsigned __int64 xr_lua_gc_slice_clock(void);
int xr_lua_gc_slice_low_memory(void);
#ifdef __cplusplus
}
#endif
