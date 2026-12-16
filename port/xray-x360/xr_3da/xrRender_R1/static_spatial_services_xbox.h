#ifndef XR_R1_STATIC_SPATIAL_SERVICES_XBOX_H
#define XR_R1_STATIC_SPATIAL_SERVICES_XBOX_H
class xrR1OriginalQueries;
class xrR1StaticAssets;
class IRender_Sector;
class IRender_Glow;
namespace collide { struct ray_cache; }
// Explicit real query owner for standalone static mode. This does not
// implement or replace the game's renderer/game-level interfaces.
void xr_r1_bind_static_spatial_queries(xrR1OriginalQueries* queries,xrR1StaticAssets* assets,float far_plane);
IRender_Sector* xr_r1_static_spatial_sector(const Fvector& position);
bool xr_r1_static_glow_ray(const Fvector& start,const Fvector& direction,float range,collide::ray_cache* cache);
float xr_r1_static_glow_far();
void xr_r1_static_glow_created(IRender_Glow* glow);
void xr_r1_static_glow_destroyed(IRender_Glow* glow);
unsigned xr_r1_static_live_glows();
#endif
