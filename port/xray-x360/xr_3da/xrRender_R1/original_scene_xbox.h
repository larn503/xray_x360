#ifndef XR_R1_ORIGINAL_SCENE_XBOX_H
#define XR_R1_ORIGINAL_SCENE_XBOX_H
#include "static_scene_xbox.h"
#include "static_environment_xbox.h"
#include "static_records_le.h"

class xrR1OriginalQueries;
class CGlowManager;
class ISpatial_DB;
class ISpatial;
class xrR1OriginalScene {
    xrR1StaticScene context;
    xrR1StaticEnvironment environment;
    xr_vector<unsigned> roots;
    xr_vector<unsigned> lod0_triangles;
    xr_vector<xr_r1_glow_fields> glows;
    unsigned normal_count,hierarchy_count,progressive_count,links,windows,portal_count,glow_count;
    const char* failure;
    bool loaded;
    xrR1OriginalQueries* queries;
    CSector* last_sector;
    unsigned last_near_hits;
    CGlowManager* glow_manager;
    ISpatial_DB* spatial_space;
    xr_vector<ISpatial*> spatial_candidates;
    bool glow_drawing;
    bool render(const Fvector& position,const Fvector& direction,const Fvector& up,const Fmatrix& projection,unsigned seed);
    xrR1OriginalScene(const xrR1OriginalScene&);
    xrR1OriginalScene& operator=(const xrR1OriginalScene&);
public:
    xrR1OriginalScene();
    ~xrR1OriginalScene();
    bool initialize(IDirect3DDevice9* device,unsigned width,unsigned height);
    bool load();
    bool load_queries();
    bool validate_glow_queries();
    bool load_glows();
    bool enable_glow_drawing();
    void set_frame_delta(float delta);
    bool render_detected_sector(const Fvector& position,const Fvector& direction,const Fvector& up,const Fmatrix& projection);
    unsigned current_sector();
    unsigned near_portal_hits() const { return last_near_hits; }
    // Whole-level all-sector reference view for visibility comparisons.
    // Original glow drawing remains a separate acceptance gate.
    bool render_all_sectors(const Fvector& position,const Fvector& direction,const Fvector& up,const Fmatrix& projection);
    // Controlled portal-clipping test: seed comes from the original doorway plane.
    // Free-camera sector detection is a separate CDB integration gate.
    bool render_portal_seed(const Fvector& position,const Fvector& direction,const Fvector& up,const Fmatrix& projection,unsigned seed);
    bool shutdown();
    const char* error() const { return failure; }
    float far_plane() const { return environment.far_plane(); }
};
#endif
