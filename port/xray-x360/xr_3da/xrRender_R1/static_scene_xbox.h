#ifndef XR_R1_STATIC_SCENE_XBOX_H
#define XR_R1_STATIC_SCENE_XBOX_H

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
#include "static_scene_assets_xbox.h"
class IRender_Visual;

// Native lifetime for the genuine R1 resource manager/backend. Scene loading
// and drawing are added to this owner, rather than a fixture IRender object.
class xrR1StaticScene {
    CResourceManager* resources;
    bool backend_ready;
    xrR1StaticAssets assets;
    xr_vector<IRender_Visual*> visuals;
    unsigned root_visual;
    const char* failure;
    xrR1StaticScene(const xrR1StaticScene&);
    xrR1StaticScene& operator=(const xrR1StaticScene&);
public:
    xrR1StaticScene();
    ~xrR1StaticScene();
    bool initialize(IDirect3DDevice9* device, unsigned width, unsigned height,bool diagnostic_material=true);
    CResourceManager* resource_manager() { return resources; } // borrowed, valid until shutdown
    xrR1StaticAssets& scene_assets() { return assets; } // borrowed by the original-scene owner
    bool load();
    void unload();
    bool render(const Fmatrix& view, const Fmatrix& projection, bool depth = true);
    const char* error() const { return failure; }
    bool shutdown();
};
#endif
#endif
