#pragma once
#ifdef _XBOX
// Optional primary-thread observations only. NULL restores ordinary rendering.
typedef void (*xr_rain_callback_xbox)(LPCSTR stage,u32 items);
void xr_rain_set_observer_xbox(xr_rain_callback_xbox callback);
struct xr_rain_metrics_xbox {
    u64 ray_ticks;
    u32 born_calls,ray_calls,hit_attempts,errors;
};
typedef void (*xr_rain_metrics_callback_xbox)(LPCSTR stage,const xr_rain_metrics_xbox& metrics);
void xr_rain_set_metrics_observer_xbox(xr_rain_metrics_callback_xbox callback);
#endif
