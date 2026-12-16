#pragma once
#ifdef _XBOX
// Optional primary-thread observation; NULL leaves ordinary rendering unchanged.
typedef void (*xr_r1_render_stage_callback_xbox)(LPCSTR stage);
void xr_r1_set_render_stage_observer_xbox(xr_r1_render_stage_callback_xbox callback);
#endif
