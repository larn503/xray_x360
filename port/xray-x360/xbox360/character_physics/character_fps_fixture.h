// Included after the RAM journal helper in the data/standing probe.
#include "../../xr_3da/xrGame/PHActorCharacter.h"
#include "../../xr_3da/xrGame/ExtendedGeom.h"
#include "../../xr_3da/xrGame/game_base_space.h"
#include "../../xr_3da/xrGame/PHMovementControl.h"

static u32 contact_count,contact_bad_material;
static float contact_mu,contact_erp,contact_cfm,contact_max_depth;
static void observe_contact(bool& collide,bool first,dContact& contact,SGameMtl* a,SGameMtl* b)
{
    // Read-only observer before the original character's InitContact.
    SGameMtl* actor=first?a:b;SGameMtl* floor=first?b:a;
    if(actor->GetID()!=90||floor->GetID()!=12)++contact_bad_material;
    if(collide)++contact_count;
    contact_mu=contact.surface.mu;contact_erp=contact.surface.soft_erp;contact_cfm=contact.surface.soft_cfm;
    contact_max_depth=_max(contact_max_depth,contact.geom.depth);
}
struct fps_owner {
    CPHMovementControl* movement;CPHActorCharacter* character;
    u32 rate,cycle,completed;float walk;bool finite;Fvector command;
};
static fps_owner* active_fps_owner=NULL;
static void fps_memory(const char* stage,u32 cycle) {
    MEMORYSTATUS status;ZeroMemory(&status,sizeof(status));status.dwLength=sizeof(status);GlobalMemoryStatus(&status);
    record("FPS_MEMORY cycle=%u stage=%s total_phys=%u avail_phys=%u xr_alloc_calls=%u source=host_or_guest_api\n",
        cycle,stage,status.dwTotalPhys,status.dwAvailPhys,Memory.stat_calls);
}
static void fps_set_command(fps_owner& owner,u32 zero_based_step) {
    owner.command.set(0,0,0);if(zero_based_step>=400&&zero_based_step<500)owner.command.x=owner.walk;
    Fvector command=owner.command;
    owner.movement->Calculate(command,Fvector().set(1,0,0),0,0,fixed_step,true);
}
static void fps_step_completed(u32 start,u32 end) {
    fps_owner& owner=*active_fps_owner;++owner.completed;
    R_ASSERT(ph_world->m_steps_num==owner.completed&&owner.completed<=1200);
    Fvector position,velocity;owner.character->GetPosition(position);owner.character->GetVelocity(velocity);
    owner.finite=owner.finite&&_valid(position)&&_valid(velocity);
    record("FPS_STATE cycle=%u rate=%u step=%u position=%.9g,%.9g,%.9g velocity=%.9g,%.9g,%.9g command=%.9g,%.9g,%.9g contacts=%u enabled=%u interval=%u,%u\n",
        owner.cycle,owner.rate,owner.completed,position.x,position.y,position.z,velocity.x,velocity.y,velocity.z,
        owner.command.x,owner.command.y,owner.command.z,contact_count,owner.character->IsEnabled()?1:0,start,end);
    if(owner.completed<1200)fps_set_command(owner,owner.completed);
}
static const char* run_actions_fixture(CDB::MODEL& model,Fbox& bounds,u32 number)
{
    string_path config_path;FS.update_path(config_path,"$game_config$","character_fixture.ltx");
    CInifile settings(config_path);
    string_path spawn_path;FS.update_path(spawn_path,"$scene_data$","character_spawn.ltx");
    CInifile spawn(spawn_path);
    Fvector foot=spawn.r_fvector3("spawn","foot");
    const u32 rate=number==0?30:(number==1?60:120);
#ifdef XR_PHYSICS_HOST_REFERENCE
    ph_reference_clock(1.f/rate,0);
#else
    Device.dwTimeGlobal=0;Device.fTimeDelta=1.f/rate;
#endif
    Fvector half=settings.r_fvector3("actor","ph_box0_size");
    Fvector center=settings.r_fvector3("actor","ph_box0_center");
    LPCSTR material=settings.r_string("actor","material");
    if(GMLib.GetMaterialIt(material)==GMLib.LastMaterial())return "actor_config_material";
    const u16 material_index=GMLib.GetMaterialIdx(material);
    const float mass=settings.r_float("actor","ph_mass");
    const float air=settings.r_float("actor","air_control_param");
    const float jump=settings.r_float("actor","jump_speed");
    const float walk=settings.r_float("actor","walk_accel");
    record("ACTOR_CONFIG cycle=%u material_index=%u mass=%.9g air=%.9g jump=%.9g half=%.9g,%.9g,%.9g center=%.9g,%.9g,%.9g\n",
        number,u32(material_index),mass,air,jump,half.x,half.y,half.z,center.x,center.y,center.z);
    fps_memory("before_world",number);
    R_ASSERT(!g_SpatialSpacePhysic);
    g_SpatialSpacePhysic=xr_new<ISpatial_DB>();g_SpatialSpacePhysic->initialize(bounds);
    ph_bind_character_profile(GAME_SINGLE,NULL);
    ph_world=xr_new<CPHWorld>();ph_bind_static_geometry(&model,&bounds);ph_world->Create();
    const char* error=NULL;
    contact_count=contact_bad_material=0;contact_mu=contact_erp=contact_cfm=contact_max_depth=0;
    {
        R_ASSERT(!pSettings);pSettings=&settings;
        CPHMovementControl movement(NULL);
        movement.AllocateCharacterObject(CPHMovementControl::actor);movement.Load("actor");
        Fbox box2;Fvector center2=settings.r_fvector3("actor","ph_box2_center");
        box2.set(center2,center2);box2.grow(settings.r_fvector3("actor","ph_box2_size"));
        movement.SetBox(2,box2);movement.ActivateBox(0);
        movement.SetAirControlParam(air);movement.SetJumpUpVelocity(jump);movement.SetMaterial(material_index);
        movement.SetPosition(foot);movement.CreateCharacter();movement.SetVelocity(Fvector().set(0,0,0));
        CPHActorCharacter& character=*static_cast<CPHActorCharacter*>(movement.PHCharacter());
        character.SetObjectContactCallback(observe_contact);
        record("MOVE_CONFIG cycle=%u walk=%.9g crash=%.9g,%.9g damage=%.9g\n",number,walk,
            settings.r_float("actor","ph_crash_speed_min"),settings.r_float("actor","ph_crash_speed_max"),
            settings.r_float("actor","ph_collision_damage_factor"));
        collide::rq_results nearest;Fvector down=foot;down.y+=.6f;
        collide::ray_defs ray(down,Fvector().set(0,-1,0),3.f,CDB::OPT_ONLYNEAREST,collide::rqtStatic);
        ph_static_ray_query(nearest,ray,NULL,NULL,NULL);
        record("STATIC_QUERY cycle=%u count=%d triangle=%d range=%.9g\n",number,nearest.r_count(),
            nearest.r_count()?nearest.r_begin()->element:-1,nearest.r_count()?nearest.r_begin()->range:-1.f);
        // Exercise the real native FPU spatial ray against the registered object.
        xr_vector<ISpatial*> hits;Fvector origin=foot;origin.x-=2;origin.y+=.9f;
        g_SpatialSpacePhysic->q_ray(hits,ISpatial_DB::O_ONLYNEAREST,STYPE_PHYSIC,origin,Fvector().set(1,0,0),4.f);
        const bool spatial=hits.size()==1&&hits[0]==static_cast<ISpatial*>(&character);
        record("SPATIAL cycle=%u ray_hits=%u identity=%u objects=%u\n",number,hits.size(),spatial?1:0,g_SpatialSpacePhysic->stat_objects);
        hits.clear_and_free();if(!spatial)error="character_spatial_ray";
        R_ASSERT(!physics_step_time_callback);fps_owner owner;
        owner.movement=&movement;owner.character=&character;owner.rate=rate;owner.cycle=number;
        owner.completed=0;owner.walk=walk;owner.finite=true;
        active_fps_owner=&owner;fps_set_command(owner,0);physics_step_time_callback=fps_step_completed;
        const u64 core_before=ph_core_timer().GetElapsed_ticks(),collision_before=ph_collision_timer().GetElapsed_ticks();
        u64 frame_ticks=0,max_frame_ticks=0;u32 zero_frames=0,min_steps=0xffffffffu,max_steps=0;
        const u32 frames=rate*12;
        for(u32 frame=0;frame<frames;++frame) {
#ifdef XR_PHYSICS_HOST_REFERENCE
            ph_reference_clock(1.f/rate,frame*1000/rate);
#else
            Device.dwTimeGlobal=frame*1000/rate;Device.fTimeDelta=1.f/rate;
#endif
            const u64 before=ph_world->m_steps_num,begin=CPU::QPC();
            ph_world->FrameStep(1.f/rate);
            const u64 elapsed=CPU::QPC()-begin;frame_ticks+=elapsed;max_frame_ticks=_max(max_frame_ticks,elapsed);
            u32 delta=u32(ph_world->m_steps_num-before);if(!delta)++zero_frames;
            min_steps=_min(min_steps,delta);max_steps=_max(max_steps,delta);
        }
        physics_step_time_callback=NULL;active_fps_owner=NULL;
        record("FPS_COUNTS cycle=%u rate=%u frames=%u callbacks=%u steps=%I64u residual=%.9g min=%u max=%u zero=%u\n",
            number,rate,frames,owner.completed,ph_world->m_steps_num,ph_world->m_frame_time,min_steps,max_steps,zero_frames);
        record("FPS_CPU cycle=%u qpc_frequency=%I64u frame_ticks=%I64u max_frame_ticks=%I64u core_ticks=%I64u collision_ticks=%I64u source=host_or_guest_api\n",
            number,CPU::qpc_freq,frame_ticks,max_frame_ticks,ph_core_timer().GetElapsed_ticks()-core_before,
            ph_collision_timer().GetElapsed_ticks()-collision_before);
        if(owner.completed!=1200||ph_world->m_steps_num!=1200)error="fps_fixed_step_count";
        if(!owner.finite)error="fps_nonfinite";
        if(!_valid(ph_world->m_frame_time)||ph_world->m_frame_time<0||ph_world->m_frame_time>=fixed_step)error="fps_residual";
        record("CONTACTS cycle=%u count=%u bad_material=%u mu=%.9g erp=%.9g cfm=%.9g max_depth=%.9g\n",
            number,contact_count,contact_bad_material,contact_mu,contact_erp,contact_cfm,contact_max_depth);
        if(!contact_count||contact_bad_material)error="character_contact_material";
        record("MOVE_QUERIES cycle=%u count=%u\n",number,ph_static_ray_query_count());
        movement.DestroyCharacter();
    }
    pSettings=NULL;
    record("CHARACTER_CLEAN cycle=%u objects=%u spatial=%u steps=%I64u\n",number,ph_world->ObjectsNumber(),g_SpatialSpacePhysic->stat_objects,ph_world->m_steps_num);
    if(ph_world->ObjectsNumber()||g_SpatialSpacePhysic->stat_objects)error="character_cleanup";
    ph_world->Destroy();xr_delete(ph_world);ph_bind_static_geometry(NULL,NULL);
    ph_unbind_character_profile();xr_delete(g_SpatialSpacePhysic);
    fps_memory("after_world_release",number);
    return error;
}
