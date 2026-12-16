#ifndef XR_R1_ORIGINAL_MATERIAL_PIPELINE_XBOX_H
#define XR_R1_ORIGINAL_MATERIAL_PIPELINE_XBOX_H
#include "static_environment_xbox.h"
bool xr_r1_create_original_scene_materials(CResourceManager& manager,IReader& level,IReader& library,
    xrR1StaticEnvironment& environment,xr_vector<ref_shader>& shaders);
#endif
