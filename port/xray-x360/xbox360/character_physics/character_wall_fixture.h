// Included after the RAM journal helper in the data/standing probe.
#include "../../xr_3da/xrGame/PHActorCharacter.h"
#include "../../xr_3da/xrGame/ExtendedGeom.h"
#include "../../xr_3da/xrGame/game_base_space.h"
#include "../../xr_3da/xrGame/PHMovementControl.h"

static u32 contact_count,contact_bad_material;
static float contact_mu,contact_erp,contact_cfm,contact_max_depth;
static u32 wall_contacts,floor_contacts,unknown_contacts,expected_surface_id;
static Fvector wall_normal;
static void observe_contact(bool& collide,bool first,dContact& contact,SGameMtl* a,SGameMtl* b)
{
    // Read-only observer before the original character's InitContact.
    SGameMtl* actor=first?a:b;SGameMtl* floor=first?b:a;
    if(actor->GetID()!=90||u32(floor->GetID())!=expected_surface_id)++contact_bad_material;
    if(collide) {
        Fvector normal;normal.set(contact.geom.normal[0],contact.geom.normal[1],contact.geom.normal[2]);
        if(_abs(normal.dotproduct(wall_normal))>.99f)++wall_contacts;
        else if(_abs(normal.y)>.99f)++floor_contacts;
        else {
            ++unknown_contacts;
            if(unknown_contacts<=3)record("WALL_UNKNOWN normal=%.9g,%.9g,%.9g point=%.9g,%.9g,%.9g depth=%.9g\n",
                normal.x,normal.y,normal.z,contact.geom.pos[0],contact.geom.pos[1],contact.geom.pos[2],contact.geom.depth);
        }
    }
    if(collide)++contact_count;
    contact_mu=contact.surface.mu;contact_erp=contact.surface.soft_erp;contact_cfm=contact.surface.soft_cfm;
    contact_max_depth=_max(contact_max_depth,contact.geom.depth);
}
static const char* run_actions_fixture(CDB::MODEL& model,Fbox& bounds,u32 number)
{
    string_path config_path;FS.update_path(config_path,"$game_config$","character_fixture.ltx");
    CInifile settings(config_path);
    string_path spawn_path;FS.update_path(spawn_path,"$scene_data$","character_spawn.ltx");
    CInifile spawn(spawn_path);
    Fvector foot=spawn.r_fvector3("spawn","foot");
    string_path wall_path;FS.update_path(wall_path,"$scene_data$","character_wall.ltx");
    CInifile wall(wall_path);const Fvector direction=wall.r_fvector3("wall","direction");
    const Fvector floor_anchor=wall.r_fvector3("wall","floor");
    const Fvector floor_normal=wall.r_fvector3("wall","floor_normal");
    wall_normal=wall.r_fvector3("wall","normal");expected_surface_id=wall.r_u32("wall","material_id");
    const float wall_distance=wall.r_float("wall","distance");
    Fvector wall_point;wall_point.mad(floor_anchor,direction,wall_distance);
    const float wall_plane=wall_normal.dotproduct(wall_point);
    wall_contacts=floor_contacts=unknown_contacts=0;
#ifdef XR_PHYSICS_HOST_REFERENCE
    ph_reference_clock(fixed_step,0);
#else
    Device.dwTimeGlobal=0;Device.fTimeDelta=fixed_step;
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
        const float radius=_min(half.x,half.z),skin=radius-radius/1.20f;
        record("WALL_CONFIG cycle=%u material_id=%u direction=%.9g,%.9g,%.9g floor=%.9g,%.9g,%.9g floor_normal=%.9g,%.9g,%.9g normal=%.9g,%.9g,%.9g distance=%.9g radius=%.9g skin=%.9g\n",
            number,expected_surface_id,direction.x,direction.y,direction.z,floor_anchor.x,floor_anchor.y,floor_anchor.z,
            floor_normal.x,floor_normal.y,floor_normal.z,wall_normal.x,wall_normal.y,wall_normal.z,wall_distance,radius,skin);
        for(u32 step=0;step<1800&&!error;++step) {
#ifdef XR_PHYSICS_HOST_REFERENCE
            ph_reference_clock(fixed_step,step*10);
#else
            Device.dwTimeGlobal=step*10;Device.fTimeDelta=fixed_step;
#endif
            Fvector command;command.set(0,0,0);if(step>=400&&step<1000)command.mul(direction,walk);
            Fvector supplied=command;movement.Calculate(supplied,direction,0,0,fixed_step,true);
            ph_world->FrameStep(fixed_step);
            Fvector position,velocity;character.GetPosition(position);character.GetVelocity(velocity);
            float gap=dInfinity;u32 shapes=0;const dSpaceID space=character.dSpace();
            for(int g=0;g<dSpaceGetNumGeoms(space);++g) {
                dGeomID geometry=dSpaceGetGeom(space,g);dxGeomUserData* data=retrieveGeomUserData(geometry);
                if(data&&data->b_static_colide) {
                    dReal box[6];dGeomGetAABB(geometry,box);float support=0;
                    for(u32 axis=0;axis<3;++axis)support+=wall_normal[axis]*box[axis*2+(wall_normal[axis]<0?1:0)];
                    gap=_min(gap,support-wall_plane);++shapes;
                }
            }
            record("WALL_STATE cycle=%u step=%u position=%.9g,%.9g,%.9g velocity=%.9g,%.9g,%.9g command=%.9g,%.9g,%.9g wall_contacts=%u floor_contacts=%u gap=%.9g shapes=%u enabled=%u\n",
                number,step+1,position.x,position.y,position.z,velocity.x,velocity.y,velocity.z,
                command.x,command.y,command.z,wall_contacts,floor_contacts,gap,shapes,character.IsEnabled()?1:0);
            if(!_valid(position)||!_valid(velocity)||!_valid(gap)||!shapes)error="wall_nonfinite_or_shape";
            if(ph_world->m_steps_num!=step+1)error="wall_fixed_steps";
        }
        record("WALL_CONTACTS cycle=%u wall=%u floor=%u unknown=%u\n",number,wall_contacts,floor_contacts,unknown_contacts);
        if(!wall_contacts||!floor_contacts||unknown_contacts)error="wall_contact_classes";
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
    return error;
}
