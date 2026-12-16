// Genuine original staircase controller tests. No synthetic collision geometry.
#include "../../xr_3da/xrGame/PHActorCharacter.h"
#include "../../xr_3da/xrGame/ExtendedGeom.h"
#include "../../xr_3da/xrGame/game_base_space.h"
#include "../../xr_3da/xrGame/PHMovementControl.h"
#include <ode/misc.h>
static u32 edge_contacts=0,edge_bad_contacts=0;
static void observe_edge_contact(bool& collide,bool first,dContact& contact,SGameMtl* a,SGameMtl* b)
{
    SGameMtl* actor=first?a:b;SGameMtl* surface=first?b:a;
    if(actor->GetID()!=90||GMLib.GetMaterialItByID(surface->GetID())==GMLib.LastMaterial()||!_valid(contact.geom.depth))++edge_bad_contacts;
    if(collide)++edge_contacts;
}
static const char* run_actions_fixture(CDB::MODEL& model,Fbox& bounds,u32 number)
{
    string_path path;FS.update_path(path,"$game_config$","character_fixture.ltx");CInifile settings(path);
    FS.update_path(path,"$scene_data$","character_edge.ltx");CInifile routes(path);
    const u32 case_id=number%2;LPCSTR section=case_id?"case1":"case0";
    Fvector foot=routes.r_fvector3(section,"foot"),direction=routes.r_fvector3(section,"direction");
    const float walk=settings.r_float("actor","walk_accel");
    LPCSTR material=settings.r_string("actor","material");
    if(GMLib.GetMaterialIt(material)==GMLib.LastMaterial())return "actor_config_material";
#ifdef XR_PHYSICS_HOST_REFERENCE
    ph_reference_clock(fixed_step,0);
#else
    Device.dwTimeGlobal=0;Device.fTimeDelta=fixed_step;
#endif
    // Test-only reproducible world initialization. The original QuickStep
    // solver randomizes row order with the CRT RNG, not only ODE's RNG.
    // No runtime/player solver, contacts or per-step forces are changed.
    srand(1);dRandSetSeed(1);
    record("EDGE_RNG cycle=%u crt_seed=1 ode_seed=1 reset_before_world=1 fixture_only=1\n",number);
    R_ASSERT(!g_SpatialSpacePhysic&&!pSettings);
    g_SpatialSpacePhysic=xr_new<ISpatial_DB>();g_SpatialSpacePhysic->initialize(bounds);
    ph_bind_character_profile(GAME_SINGLE,NULL);ph_world=xr_new<CPHWorld>();
    ph_bind_static_geometry(&model,&bounds);ph_world->Create();
    const char* error=NULL;edge_contacts=edge_bad_contacts=0;pSettings=&settings;
    {
        CPHMovementControl movement(NULL);movement.AllocateCharacterObject(CPHMovementControl::actor);movement.Load("actor");
        movement.ActivateBox(0);movement.SetAirControlParam(settings.r_float("actor","air_control_param"));
        movement.SetJumpUpVelocity(settings.r_float("actor","jump_speed"));movement.SetMaterial(GMLib.GetMaterialIdx(material));
        movement.SetPosition(foot);movement.CreateCharacter();movement.SetVelocity(Fvector().set(0,0,0));
        CPHActorCharacter& character=*static_cast<CPHActorCharacter*>(movement.PHCharacter());
        character.SetObjectContactCallback(observe_edge_contact);
        dGeomID wheel=NULL;u32 spheres=0,shapes=0;
        for(int i=0;i<dSpaceGetNumGeoms(character.dSpace());++i){
            dGeomID geom=dSpaceGetGeom(character.dSpace(),i);dxGeomUserData* data=retrieveGeomUserData(geom);
            if(data&&data->b_static_colide){++shapes;if(dGeomGetClass(geom)==dSphereClass){wheel=geom;++spheres;}}
        }
        R_ASSERT(wheel&&spheres==1&&shapes==3);const float radius=dGeomSphereGetRadius(wheel);
        record("EDGE_CONFIG cycle=%u case=%u foot=%.9g,%.9g,%.9g direction=%.9g,%.9g,%.9g walk=%.9g radius=%.9g shapes=%u steps=1200\n",
            number,case_id,foot.x,foot.y,foot.z,direction.x,direction.y,direction.z,walk,radius,shapes);
        for(u32 step=0;step<1200&&!error;++step){
#ifdef XR_PHYSICS_HOST_REFERENCE
            ph_reference_clock(fixed_step,step*10);
#else
            Device.dwTimeGlobal=step*10;Device.fTimeDelta=fixed_step;
#endif
            Fvector command;command.set(0,0,0);if(step>=400&&step<600)command.mul(direction,walk);
            Fvector supplied=command;movement.Calculate(supplied,direction,0,0,fixed_step,true);ph_world->FrameStep(fixed_step);
            Fvector position,velocity,center;character.GetPosition(position);character.GetVelocity(velocity);
            const dReal* sphere=dGeomGetPosition(wheel);center.set(sphere[0],sphere[1],sphere[2]);
            record("EDGE_STATE cycle=%u case=%u step=%u position=%.9g,%.9g,%.9g velocity=%.9g,%.9g,%.9g command=%.9g,%.9g,%.9g wheel=%.9g,%.9g,%.9g contacts=%u environment=%u\n",
                number,case_id,step+1,position.x,position.y,position.z,velocity.x,velocity.y,velocity.z,command.x,command.y,command.z,center.x,center.y,center.z,edge_contacts,u32(movement.Environment()));
            if(!_valid(position)||!_valid(velocity)||!_valid(center))error="edge_nonfinite";
            if(ph_world->m_steps_num!=step+1)error="edge_fixed_steps";
        }
        record("EDGE_CONTACTS cycle=%u count=%u bad=%u\n",number,edge_contacts,edge_bad_contacts);
        if(!edge_contacts||edge_bad_contacts)error="edge_contact_material";
        movement.DestroyCharacter();
    }
    pSettings=NULL;
    record("CHARACTER_CLEAN cycle=%u objects=%u spatial=%u steps=%I64u\n",number,ph_world->ObjectsNumber(),g_SpatialSpacePhysic->stat_objects,ph_world->m_steps_num);
    if(ph_world->ObjectsNumber()||g_SpatialSpacePhysic->stat_objects)error="character_cleanup";
    ph_world->Destroy();xr_delete(ph_world);ph_bind_static_geometry(NULL,NULL);
    ph_unbind_character_profile();xr_delete(g_SpatialSpacePhysic);return error;
}
