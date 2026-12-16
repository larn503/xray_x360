#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned __int64 xr_ogg_ticks;
enum xr_ogg_phase { xr_ogg_header, xr_ogg_initial, xr_ogg_tail, xr_ogg_links, xr_ogg_position, xr_ogg_setup, xr_ogg_phase_count };
enum xr_ogg_setup_kind { xr_ogg_setup_hit, xr_ogg_setup_miss, xr_ogg_setup_reopen };
struct xr_ogg_sample {
    xr_ogg_ticks ticks[xr_ogg_phase_count];
    xr_ogg_ticks inspection_calls, eligible, bypassed, checked, different, fallback;
    xr_ogg_ticks setup_hits, setup_misses, setup_reopens;
};

xr_ogg_ticks xr_ogg_stage_begin(void);
void xr_ogg_stage_end(enum xr_ogg_phase phase,xr_ogg_ticks start);
void xr_ogg_metadata_bypassed(void);
void xr_ogg_metadata_take(struct xr_ogg_sample* out);
void xr_ogg_metadata_total(struct xr_ogg_sample* out);
void xr_ogg_setup_event(enum xr_ogg_setup_kind event);
unsigned int xr_ogg_setup_storage(void);
extern unsigned xr_ogg_metadata_mode;
extern unsigned xr_ogg_setup_mode;

#ifdef __cplusplus
}
#endif
