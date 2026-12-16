#pragma once
#ifdef _XBOX
// Optional primary-thread observation after genuine late R1 methods.
// NULL restores ordinary rendering; the observer owns its lifetime.
typedef void (*xr_r1_late_stage_callback_xbox)(LPCSTR stage);
void xr_r1_set_late_stage_observer_xbox(xr_r1_late_stage_callback_xbox callback);
#endif
