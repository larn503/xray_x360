#ifndef XR_R1_STATIC_ENVIRONMENT_XBOX_H
#define XR_R1_STATIC_ENVIRONMENT_XBOX_H
#include "../r_constants.h"
class CResourceManager;

// A deterministic original weather descriptor for the static level viewer.
// It owns real constant values, without a gameplay persistent/environment object.
class xrR1StaticEnvironment : public R_constant_setup {
    Fvector ambient,sun_color,sun_direction,fog_color;
    Fvector4 hemi_color;
    float fog_near,fog_far,view_far;
    bool ready;
    virtual void setup(R_constant* constant);
public:
    xrR1StaticEnvironment() : ready(false) {}
    bool load(LPCSTR filename,LPCSTR section);
    bool bind(CResourceManager& manager);
    void unbind(CResourceManager& manager);
    float far_plane() const { return view_far; }
};
#endif
