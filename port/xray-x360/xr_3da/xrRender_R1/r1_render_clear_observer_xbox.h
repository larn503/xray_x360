#pragma once
#ifdef _XBOX
#include "r1_render_stage_observer_xbox.h"
// Separate subscription keeps the existing opaque/sky observer protocol intact.
void xr_r1_set_render_clear_observer_xbox(xr_r1_render_stage_callback_xbox callback);
#endif
