#ifndef XR_CORDON_USERDATA_SPANS_H
#define XR_CORDON_USERDATA_SPANS_H

#ifdef __cplusplus
extern "C" {
#endif
struct lua_State;
typedef struct UserdataSpanStats {
    unsigned advances, inspected, eligible, spans, skipped, used;
    unsigned __int64 prepare_ticks, peak_prepare;
} UserdataSpanStats;
void xr_userdata_span_prepare(struct lua_State* L, unsigned budget);
void xr_userdata_span_snapshot(UserdataSpanStats* out);
void xr_userdata_span_reset_stats(void);
int xr_userdata_span_fixture_mark(struct lua_State* L);
int xr_userdata_span_fixture_atomic(struct lua_State* L);
#ifdef __cplusplus
}
#endif
#endif
