#pragma once
#ifdef _XBOX
// Optional primary-thread observation after genuine secondary-priority draws.
// The observer owns its lifetime; NULL restores the ordinary rendering path.
typedef void (*xr_r1_post_static_callback_xbox)(LPCSTR stage);
void xr_r1_set_post_static_observer_xbox(xr_r1_post_static_callback_xbox callback);
#endif
