#pragma once

inline float r1_display_fog_scale_xbox()
{
    // Core.Params is fixed before the renderer starts in each benchmark process.
    static const float scale =
        strstr(Core.Params, "-r1_display_fog_20") ? 0.20f :
        strstr(Core.Params, "-r1_display_fog_60") ? 0.60f :
        strstr(Core.Params, "-r1_display_fog_75") ? 0.75f : 1.0f;
    return scale;
}
