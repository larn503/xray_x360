#include "stdafx.h"
#include "original_queries_xbox.h"
#include "static_scene_assets_xbox.h"
#include "../xrRender/r__sector.h"
#include "static_spatial_services_xbox.h"
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
namespace {
    xrR1OriginalQueries* spatial_queries=NULL;
    xrR1StaticAssets* spatial_assets=NULL;
    float spatial_far=0;
    xr_vector<IRender_Glow*> live_glows; // weak lifetime records, not owning refs
}
void xr_r1_bind_static_spatial_queries(xrR1OriginalQueries* queries,xrR1StaticAssets* assets,float far_plane)
{
    R_ASSERT((queries!=NULL)==(assets!=NULL));
    R_ASSERT(!queries || far_plane>0);
    if (!queries) { R_ASSERT(live_glows.empty());live_glows.clear_and_free(); }
    spatial_queries=queries;spatial_assets=assets;spatial_far=far_plane;
}
IRender_Sector* xr_r1_static_spatial_sector(const Fvector& position)
{
    R_ASSERT(spatial_queries && spatial_assets);
    return spatial_queries->detect(position,*spatial_assets,false);
}
bool xr_r1_static_glow_ray(const Fvector& start,const Fvector& direction,float range,collide::ray_cache* cache)
{
    R_ASSERT(spatial_queries && spatial_assets);
    return spatial_queries->occluded(start,direction,range,cache);
}
float xr_r1_static_glow_far()
{
    R_ASSERT(spatial_queries && spatial_far>0);return spatial_far;
}
void xr_r1_static_glow_created(IRender_Glow* glow)
{
    R_ASSERT(spatial_queries && glow);
    R_ASSERT(std::find(live_glows.begin(),live_glows.end(),glow)==live_glows.end());
    live_glows.push_back(glow);
}
void xr_r1_static_glow_destroyed(IRender_Glow* glow)
{
    xr_vector<IRender_Glow*>::iterator it=std::find(live_glows.begin(),live_glows.end(),glow);
    R_ASSERT2(it!=live_glows.end(),"Unregistered original static glow destruction");
    live_glows.erase(it);
}
unsigned xr_r1_static_live_glows() { return live_glows.size(); }
#endif
