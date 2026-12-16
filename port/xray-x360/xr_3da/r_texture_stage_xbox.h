#pragma once

#ifdef _XBOX
#include "Shader.h"

inline bool xr_r1_texture_stage_valid_xbox(u32 stage)
{
    return stage < 16 || (stage >= 256 && stage < 261);
}

inline bool xr_r1_texture_stages_valid_xbox(const STextureList* list)
{
    if (!list) return false;
    for (STextureList::const_iterator it = list->begin(); it != list->end(); ++it) {
        const u32 stage = it->first;
        if (!xr_r1_texture_stage_valid_xbox(stage)) return false;
    }
    return true;
}
#endif
