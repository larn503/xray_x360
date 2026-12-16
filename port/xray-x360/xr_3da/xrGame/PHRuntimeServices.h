#ifndef PH_RUNTIME_SERVICES_H
#define PH_RUNTIME_SERVICES_H
#include "PhysicsCommon.h"
#include "../xr_collide_defs.h"
#include "../pure.h"

// Geometry and measured time are supplied by the real native owner, without
// fabricating a CLevel or CStats. The ordinary game keeps its original services.
#if defined(XR_PHYSICS_RUNTIME) && (defined(_XBOX) || defined(XR_PHYSICS_HOST_REFERENCE))
void ph_bind_static_geometry(CDB::MODEL* model, const Fbox* bounds);
CDB::MODEL* ph_static_model();
const Fbox& ph_static_bounds();
CStatTimer& ph_collision_timer();
CStatTimer& ph_core_timer();
CStatTimer& ph_frame_timer();
void ph_bind_character_profile(u32 game_type,ContactCallbackFun* static_effects);
void ph_unbind_character_profile();
u32 ph_game_type();
bool ph_single_player();
ContactCallbackFun* ph_character_static_effects();
__declspec(noreturn) void ph_character_unsupported(const char* feature);
BOOL ph_static_ray_query(collide::rq_results& result,const collide::ray_defs& ray,
    collide::rq_callback* callback,LPVOID user_data,CObject* ignore);
u32 ph_static_ray_query_count();
CRegistrator<pureFrame>& ph_frame_registry(bool multithreaded);
float ph_frame_delta();
u32 ph_time_ms();
#ifdef XR_PHYSICS_HOST_REFERENCE
void ph_reference_clock(float frame_delta,u32 time_ms);
#endif
#else
#include "Level.h"
IC CDB::MODEL* ph_static_model() { return Level().ObjectSpace.GetStaticModel(); }
IC const Fbox& ph_static_bounds() { return Level().ObjectSpace.GetBoundingVolume(); }
IC CStatTimer& ph_collision_timer() { return Device.Statistic->ph_collision; }
IC CStatTimer& ph_core_timer() { return Device.Statistic->ph_core; }
IC CStatTimer& ph_frame_timer() { return Device.Statistic->Physics; }
IC u32 ph_game_type() { return GameID(); }
IC bool ph_single_player() { return IsGameTypeSingle(); }
IC ContactCallbackFun* ph_character_static_effects() { return CharacterContactShotMark; }
IC BOOL ph_static_ray_query(collide::rq_results& result,const collide::ray_defs& ray,
    collide::rq_callback* callback,LPVOID user_data,CObject* ignore)
{ return g_pGameLevel->ObjectSpace.RayQuery(result,ray,callback,user_data,NULL,ignore); }
IC CRegistrator<pureFrame>& ph_frame_registry(bool multithreaded)
{ return multithreaded?Device.seqFrameMT:Device.seqFrame; }
IC float ph_frame_delta() { return Device.fTimeDelta; }
IC u32 ph_time_ms() { return Device.dwTimeGlobal; }
#endif
IC CDB::TRI* ph_static_triangles() { return ph_static_model()->get_tris(); }
IC Fvector* ph_static_vertices() { return ph_static_model()->get_verts(); }

#endif
