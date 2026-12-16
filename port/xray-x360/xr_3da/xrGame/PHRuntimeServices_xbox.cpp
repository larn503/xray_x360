#include "stdafx.h"
#include "PHRuntimeServices.h"
#include "PHWorld.h"
#include "GameMtlLib.h"
#include "game_base_space.h"

#if defined(XR_PHYSICS_RUNTIME) && (defined(_XBOX) || defined(XR_PHYSICS_HOST_REFERENCE))
extern CPHWorld* ph_world;
// Actual material library owner. Empty-world probes do not sample materials;
// original material loading is a separate required gate before any character.
CGameMtlLibrary GMLib;
namespace {
    CDB::MODEL* geometry = NULL;
    const Fbox* geometry_bounds = NULL;
    CStatTimer collision_time, core_time, frame_time;
    u32 character_game_type=u32(-1);
    ContactCallbackFun* character_effects=NULL;
    CDB::COLLIDER* static_ray_collider=NULL;
    collide::rq_results* static_ray_scratch=NULL;
    xrCriticalSection static_ray_lock;
    u32 static_ray_count=0;
#ifdef XR_PHYSICS_HOST_REFERENCE
    CRegistrator<pureFrame> reference_frames,reference_mt_frames;
    float reference_delta=.01f;
    u32 reference_time=0;
#endif
}
void ph_bind_static_geometry(CDB::MODEL* model, const Fbox* bounds)
{
    R_ASSERT((model != NULL) == (bounds != NULL));
    R_ASSERT(!ph_world || !ph_world->Exist());
    if (model) {
        R_ASSERT(!geometry && model->get_verts_count() >= 4 && model->get_tris_count() >= 2);
        R_ASSERT(_valid(bounds->min) && _valid(bounds->max));
        R_ASSERT(bounds->min.x <= bounds->max.x && bounds->min.y <= bounds->max.y && bounds->min.z <= bounds->max.z);
        R_ASSERT(!static_ray_collider&&!static_ray_scratch);
        static_ray_collider=xr_new<CDB::COLLIDER>();
        static_ray_scratch=xr_new<collide::rq_results>();static_ray_count=0;
    } else {
        xr_delete(static_ray_scratch);xr_delete(static_ray_collider);
    }
    geometry=model;geometry_bounds=bounds;
}
CDB::MODEL* ph_static_model()
{
    R_ASSERT2(geometry && geometry_bounds,"Native physics static CDB model is not bound");
    return geometry;
}
const Fbox& ph_static_bounds()
{
    R_ASSERT2(geometry && geometry_bounds,"Native physics CFORM bounds are not bound");
    return *geometry_bounds;
}
CStatTimer& ph_collision_timer() { return collision_time; }
CStatTimer& ph_core_timer() { return core_time; }
CStatTimer& ph_frame_timer() { return frame_time; }
void ph_bind_character_profile(u32 game_type,ContactCallbackFun* static_effects)
{
    R_ASSERT(!ph_world||!ph_world->Exist());
    R_ASSERT(character_game_type==u32(-1));
    R_ASSERT2(game_type==GAME_SINGLE,"Native character profile supports single-player only");
    character_game_type=game_type;character_effects=static_effects;
    Msg("PH_CHARACTER_PROFILE game_type=%u static_contact_effects=%s",game_type,
        static_effects?"owner_callback":"disabled_no_pair_media");
}
void ph_unbind_character_profile()
{
    R_ASSERT(!ph_world||!ph_world->Exist());
    character_game_type=u32(-1);character_effects=NULL;
}
u32 ph_game_type()
{
    R_ASSERT2(character_game_type==GAME_SINGLE,"Native character game mode is not bound");
    return character_game_type;
}
bool ph_single_player() { return ph_game_type()==GAME_SINGLE; }
ContactCallbackFun* ph_character_static_effects()
{
    ph_game_type();return character_effects;
}
__declspec(noreturn) void ph_character_unsupported(const char* feature)
{
    string256 message;
    _snprintf(message,sizeof(message)-1,"Native static character profile does not support: %s",feature);
    message[sizeof(message)-1]=0;
    FATAL(message);
    abort();
}
BOOL ph_static_ray_query(collide::rq_results& result,const collide::ray_defs& ray,
    collide::rq_callback* callback,LPVOID user_data,CObject* ignore)
{
    // The static portion of CObjectSpace::_RayQuery2, using real native model
    // ownership. Static queries do not sample the ignored dynamic game object.
    R_ASSERT2(ray.tgt==collide::rqtStatic,"Native character query requires static target");
    R_ASSERT(static_ray_collider&&static_ray_scratch);(void)ignore;
    static_ray_lock.Enter();++static_ray_count;
    result.r_clear();static_ray_scratch->r_clear();
    static_ray_collider->ray_options(ray.flags);
    static_ray_collider->ray_query(ph_static_model(),ray.start,ray.dir,ray.range);
    for(int i=0;i<static_ray_collider->r_count();++i) {
        CDB::RESULT& hit=static_ray_collider->r_begin()[i];collide::rq_result item;
        item.set(NULL,hit.range,hit.id);static_ray_scratch->append_result(item);
    }
    static_ray_scratch->r_sort();
    for(int i=0;i<static_ray_scratch->r_count();++i) {
        collide::rq_result& hit=static_ray_scratch->r_begin()[i];result.append_result(hit);
        if(callback&&!callback(hit,user_data))break;
        if(ray.flags&(CDB::OPT_ONLYNEAREST|CDB::OPT_ONLYFIRST))break;
    }
    BOOL count=result.r_count();static_ray_lock.Leave();return count;
}
u32 ph_static_ray_query_count() { return static_ray_count; }
CRegistrator<pureFrame>& ph_frame_registry(bool multithreaded)
{
#ifdef XR_PHYSICS_HOST_REFERENCE
    return multithreaded?reference_mt_frames:reference_frames;
#else
    return multithreaded?Device.seqFrameMT:Device.seqFrame;
#endif
}
float ph_frame_delta()
{
#ifdef XR_PHYSICS_HOST_REFERENCE
    return reference_delta;
#else
    return Device.fTimeDelta;
#endif
}
u32 ph_time_ms()
{
#ifdef XR_PHYSICS_HOST_REFERENCE
    return reference_time;
#else
    return Device.dwTimeGlobal;
#endif
}
#ifdef XR_PHYSICS_HOST_REFERENCE
void ph_reference_clock(float frame_delta,u32 time_ms)
{
    R_ASSERT(_valid(frame_delta)&&frame_delta>=0);reference_delta=frame_delta;reference_time=time_ms;
}
#endif
#endif
