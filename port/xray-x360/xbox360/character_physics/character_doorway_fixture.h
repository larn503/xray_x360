#ifdef XR_CHARACTER_FIRSTEYE_FIXTURE
#include "../../xr_3da/xrGame/CameraFirstEye.h"
#include "../../xr_3da/xrGame/ActorCameraPosition.h"
#include "../../xr_3da/xrGame/xr_level_controller.h"
#endif
#ifdef XR_CHARACTER_CONTROL_FIXTURE
#include "character_control_fixture.h"
#endif
// Included after the RAM journal helper in the data/standing probe.
#include "../../xr_3da/xrGame/PHActorCharacter.h"
#include "../../xr_3da/xrGame/ExtendedGeom.h"
#include "../../xr_3da/xrGame/game_base_space.h"
#include "../../xr_3da/xrGame/PHMovementControl.h"

static u32 contact_count,contact_bad_material;
static float contact_mu,contact_erp,contact_cfm,contact_max_depth;
struct doorway_material_contacts {u32 count,floor,edge;float mu,erp,cfm,depth;};
static doorway_material_contacts doorway_materials[2];
static void observe_contact(bool& collide,bool first,dContact& contact,SGameMtl* a,SGameMtl* b)
{
    SGameMtl* actor=first?a:b;SGameMtl* surface=first?b:a;
    const int ident=surface->GetID();Fvector normal;normal.set(contact.geom.normal[0],contact.geom.normal[1],contact.geom.normal[2]);
    if(actor->GetID()!=90||(ident!=3&&ident!=5)||!_valid(normal)||_abs(normal.square_magnitude()-1.f)>.001f) {
        ++contact_bad_material;if(contact_bad_material<=3)record("DOOR_UNKNOWN actor=%d surface=%d normal=%.9g,%.9g,%.9g\n",actor->GetID(),ident,normal.x,normal.y,normal.z);
        return;
    }
    if(collide) {
        ++contact_count;doorway_material_contacts& row=doorway_materials[ident==3?0:1];++row.count;
        if(_abs(normal.y)>.9f)++row.floor;else ++row.edge;
        row.mu=contact.surface.mu;row.erp=contact.surface.soft_erp;row.cfm=contact.surface.soft_cfm;row.depth=_max(row.depth,contact.geom.depth);
    }
    contact_mu=contact.surface.mu;contact_erp=contact.surface.soft_erp;contact_cfm=contact.surface.soft_cfm;
    contact_max_depth=_max(contact_max_depth,contact.geom.depth);
}
class doorway_step_observer : public CPHUpdateObject {
    CPHActorCharacter& character;
public:
    Fvector force,post;bool walk_on,wall;u32 tune_count,data_count;
    doorway_step_observer(CPHActorCharacter& value):character(value),walk_on(false),wall(false),tune_count(0),data_count(0){force.set(0,0,0);post.set(0,0,0);}
    virtual void PhTune(dReal step){R_ASSERT(step==fixed_step);++tune_count;character.RuntimeControlState(force,walk_on,wall);}
    virtual void PhDataUpdate(dReal step){R_ASSERT(step==fixed_step);++data_count;character.GetPosition(post);}
};
static void doorway_sector(u32 cycle,u32 step,const Fvector& position)
{
    collide::rq_results hits;collide::ray_defs ray(Fvector().add(position,Fvector().set(0,1,0)),Fvector().set(0,-1,0),3.f,CDB::OPT_ONLYNEAREST,collide::rqtStatic);
    ph_static_ray_query(hits,ray,NULL,NULL,NULL);
    const int triangle=hits.r_count()?hits.r_begin()->element:-1;
    const int sector=triangle>=0?int(ph_static_triangles()[triangle].sector):-1;
    record("DOOR_SECTOR cycle=%u step=%u count=%d triangle=%d sector=%d range=%.9g\n",cycle,step,hits.r_count(),triangle,sector,hits.r_count()?hits.r_begin()->range:-1.f);
}
static const char* run_actions_fixture(CDB::MODEL& model,Fbox& bounds,u32 number)
{
    string_path config_path;FS.update_path(config_path,"$game_config$","character_fixture.ltx");
    CInifile settings(config_path);
    string_path spawn_path;FS.update_path(spawn_path,"$scene_data$","character_spawn.ltx");
    CInifile spawn(spawn_path);
    Fvector foot=spawn.r_fvector3("spawn","foot");
    string_path door_path;FS.update_path(door_path,"$scene_data$","character_doorway.ltx");CInifile door(door_path);
    const Fvector direction=door.r_fvector3("door","direction"),portal_point=door.r_fvector3("door","plane");
    ZeroMemory(doorway_materials,sizeof(doorway_materials));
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
        dGeomID wheel=NULL;u32 spheres=0,shapes=0;const dSpaceID space=character.dSpace();
        for(int g=0;g<dSpaceGetNumGeoms(space);++g) {
            dGeomID geometry=dSpaceGetGeom(space,g);dxGeomUserData* data=retrieveGeomUserData(geometry);
            if(data&&data->b_static_colide){++shapes;if(dGeomGetClass(geometry)==dSphereClass){wheel=geometry;++spheres;}}
        }
        R_ASSERT(wheel&&spheres==1&&shapes==3);const float radius=dGeomSphereGetRadius(wheel);
        record("DOOR_CONFIG cycle=%u portal=%u direction=%.9g,%.9g,%.9g plane=%.9g,%.9g,%.9g radius=%.9g shapes=%u\n",
            number,door.r_u32("door","portal"),direction.x,direction.y,direction.z,portal_point.x,portal_point.y,portal_point.z,radius,shapes);
        doorway_step_observer observer(character);observer.Activate();R_ASSERT(ph_world->UpdateObjectsNumber()==1);
#ifdef XR_CHARACTER_FIRSTEYE_FIXTURE
        CCameraFirstEye camera(NULL,0);camera.Load("actor_firsteye_cam");
        camera.f_fov=67.5f;camera.f_aspect=1.f;
#ifdef XR_CHARACTER_CONTROL_FIXTURE
        const actor_control_factors factors=control_factors(settings);control_math_table(number,factors);
        if(number==1)camera.Move(kRIGHT,PI);
        if(number==2)camera.Move(kLEFT,PI_DIV_4);
        Fvector initial_eye=foot;initial_eye.y+=actor_camera_height(settings.r_float("actor","camera_height_factor"),movement.Box());
        Fvector initial_noise;initial_noise.set(0,0,0);camera.Update(initial_eye,initial_noise);
#endif
        float previous_camera_y=foot.y;const float height_factor=settings.r_float("actor","camera_height_factor");
        record("EYE_CONFIG cycle=%u factor=%.9g rot=%.9g,%.9g,%.9g pitch=%.9g,%.9g yaw=%.9g,%.9g fov=%.9g\n",number,height_factor,
            camera.rot_speed.x,camera.rot_speed.y,camera.rot_speed.z,camera.lim_pitch.x,camera.lim_pitch.y,camera.lim_yaw.x,camera.lim_yaw.y,camera.f_fov);
#endif
        for(u32 step=0;step<2400&&!error;++step) {
#ifdef XR_PHYSICS_HOST_REFERENCE
            ph_reference_clock(fixed_step,step*10);
#else
            Device.dwTimeGlobal=step*10;Device.fTimeDelta=fixed_step;
#endif
            Fvector command;command.set(0,0,0);Fvector camera_direction=direction;
#ifdef XR_CHARACTER_CONTROL_FIXTURE
            const u32 keys=(step>=400&&step<500)?(number==0?1:(number==1?2:9)):0;
            command=control_command(keys,0,camera.GetWorldYaw(),factors);camera_direction=camera.vDirection;
            record("CONTROL_INPUT cycle=%u step=%u keys=%u model_yaw=%.9g world=%.9g,%.9g,%.9g\n",
                number,step+1,keys,camera.GetWorldYaw(),command.x,command.y,command.z);
#else
            if(step>=400&&step<500)command.mul(direction,walk);
#endif
            Fvector supplied=command;movement.Calculate(supplied,camera_direction,0,0,fixed_step,true);ph_world->FrameStep(fixed_step);
            Fvector position,velocity,center;character.GetPosition(position);character.GetVelocity(velocity);
            const dReal* sphere=dGeomGetPosition(wheel);center.set(sphere[0],sphere[1],sphere[2]);
            record("DOOR_STATE cycle=%u step=%u position=%.9g,%.9g,%.9g velocity=%.9g,%.9g,%.9g command=%.9g,%.9g,%.9g wheel=%.9g,%.9g,%.9g force=%.9g,%.9g,%.9g walk_on=%u wall=%u contacts=%u foot_material=%u\n",
                number,step+1,position.x,position.y,position.z,velocity.x,velocity.y,velocity.z,command.x,command.y,command.z,
                center.x,center.y,center.z,observer.force.x,observer.force.y,observer.force.z,observer.walk_on?1:0,observer.wall?1:0,contact_count,u32(character.LastMaterialIDX()));
#ifdef XR_CHARACTER_FIRSTEYE_FIXTURE
            int look=-1;float look_value=0;
            if(step>=600&&step<650)look=kRIGHT;
            if(step>=650&&step<700)look=kLEFT;
            if(step>=700&&step<800)look=kUP;
            if(step>=800&&step<900)look=kDOWN;
            if(step>=900&&step<950)look=kUP;
            if(step>=1000&&step<1050){look=kRIGHT;look_value=.005f;}
            if(step>=1050&&step<1100){look=kLEFT;look_value=.005f;}
            if(look>=0)camera.Move(look,look_value,1.f);
            const float eye_height=actor_camera_height(height_factor,movement.Box());
            Fvector eye;eye.set(0,eye_height,0);
            const bool ground=movement.Environment()==CPHMovementControl::peOnGround;
            actor_camera_stair_position(eye,fixed_step,position.y,ground,previous_camera_y);eye.add(position);
            Fvector noise;noise.set(0,0,0);camera.Update(eye,noise);
            record("EYE_STATE cycle=%u step=%u position=%.9g,%.9g,%.9g direction=%.9g,%.9g,%.9g up=%.9g,%.9g,%.9g angles=%.9g,%.9g world=%.9g,%.9g height=%.9g previous_y=%.9g ground=%u look=%d value=%.9g\n",
                number,step+1,camera.vPosition.x,camera.vPosition.y,camera.vPosition.z,camera.vDirection.x,camera.vDirection.y,camera.vDirection.z,
                camera.vNormal.x,camera.vNormal.y,camera.vNormal.z,camera.yaw,camera.pitch,camera.GetWorldYaw(),camera.GetWorldPitch(),eye_height,previous_camera_y,ground?1:0,look,look_value);
#endif
            if(step+1==300||step+1==600||step+1==2400)doorway_sector(number,step+1,position);
            if(!_valid(position)||!_valid(velocity)||!_valid(center)||!_valid(observer.force))error="door_nonfinite";
            if(ph_world->m_steps_num!=step+1||observer.tune_count!=step+1||observer.data_count!=step+1)error="door_step_observer_count";
            if(!position.similar(observer.post,.000001f))error="door_observer_position";
        }
        observer.Deactivate();
        record("DOOR_OBSERVER cycle=%u tune=%u data=%u updates_after=%u\n",number,observer.tune_count,observer.data_count,ph_world->UpdateObjectsNumber());
        for(u32 index=0;index<2;++index) {
            const doorway_material_contacts& row=doorway_materials[index];
            record("DOOR_MATERIAL cycle=%u id=%u count=%u floor=%u edge=%u mu=%.9g erp=%.9g cfm=%.9g max_depth=%.9g stage=before_character_filter\n",
                number,index==0?3:5,row.count,row.floor,row.edge,row.mu,row.erp,row.cfm,row.depth);
            if(!row.count)error="door_material_not_observed";
        }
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
