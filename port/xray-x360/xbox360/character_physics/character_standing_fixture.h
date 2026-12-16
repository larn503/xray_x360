// Included after the RAM journal helper in the data/standing probe.
#include "../../xr_3da/xrGame/PHActorCharacter.h"
#include "../../xr_3da/xrGame/game_base_space.h"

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
static const char* run_standing_fixture(CDB::MODEL& model,Fbox& bounds,u32 number)
{
    CInifile settings("game:\\config\\character_fixture.ltx");
    CInifile spawn("game:\\source\\character_spawn.ltx");
    Fvector foot=spawn.r_fvector3("spawn","foot");
    Fvector half=settings.r_fvector3("actor","ph_box0_size");
    Fvector center=settings.r_fvector3("actor","ph_box0_center");
    LPCSTR material=settings.r_string("actor","material");
    if(GMLib.GetMaterialIt(material)==GMLib.LastMaterial())return "actor_config_material";
    const u16 material_index=GMLib.GetMaterialIdx(material);
    const float mass=settings.r_float("actor","ph_mass");
    const float air=settings.r_float("actor","air_control_param");
    const float jump=settings.r_float("actor","jump_speed");
    record("ACTOR_CONFIG cycle=%u material_index=%u mass=%.9g air=%.9g jump=%.9g half=%.9g,%.9g,%.9g center=%.9g,%.9g,%.9g\n",
        number,u32(material_index),mass,air,jump,half.x,half.y,half.z,center.x,center.y,center.z);
    R_ASSERT(!g_SpatialSpacePhysic);
    g_SpatialSpacePhysic=xr_new<ISpatial_DB>();g_SpatialSpacePhysic->initialize(bounds);
    ph_bind_character_profile(GAME_SINGLE,NULL);
    ph_world=xr_new<CPHWorld>();ph_bind_static_geometry(&model,&bounds);ph_world->Create();
    const char* error=NULL;
    contact_count=contact_bad_material=0;contact_mu=contact_erp=contact_cfm=contact_max_depth=0;
    {
        CPHActorCharacter character;
        character.SetMas(mass);character.SetAirControlFactor(air);character.SetJupmUpVelocity(jump);
        dVector3 sizes={2*half.x,2*half.y,2*half.z,0};
        character.Create(sizes);character.SetMaterial(material_index);
        character.SetPosition(foot);character.SetVelocity(Fvector().set(0,0,0));
        character.SetAcceleration(Fvector().set(0,0,0));character.SetCamDir(Fvector().set(0,0,1));
        character.SetObjectContactCallback(observe_contact);
        // Exercise the real native FPU spatial ray against the registered object.
        xr_vector<ISpatial*> hits;Fvector origin=foot;origin.x-=2;origin.y+=.9f;
        g_SpatialSpacePhysic->q_ray(hits,ISpatial_DB::O_ONLYNEAREST,STYPE_PHYSIC,origin,Fvector().set(1,0,0),4.f);
        const bool spatial=hits.size()==1&&hits[0]==static_cast<ISpatial*>(&character);
        record("SPATIAL cycle=%u ray_hits=%u identity=%u objects=%u\n",number,hits.size(),spatial?1:0,g_SpatialSpacePhysic->stat_objects);
        hits.clear_and_free();if(!spatial)error="character_spatial_ray";
        for(u32 step=0;step<1000&&!error;++step) {
            ph_world->FrameStep(fixed_step);
            Fvector position,velocity;character.GetPosition(position);character.GetVelocity(velocity);
            record("STAND cycle=%u step=%u position=%.9g,%.9g,%.9g velocity=%.9g,%.9g,%.9g contacts=%u enabled=%u\n",
                number,step+1,position.x,position.y,position.z,velocity.x,velocity.y,velocity.z,contact_count,character.IsEnabled()?1:0);
            if(!_valid(position)||!_valid(velocity))error="character_nonfinite";
            if(ph_world->m_steps_num!=step+1)error="character_fixed_steps";
        }
        record("CONTACTS cycle=%u count=%u bad_material=%u mu=%.9g erp=%.9g cfm=%.9g max_depth=%.9g\n",
            number,contact_count,contact_bad_material,contact_mu,contact_erp,contact_cfm,contact_max_depth);
        if(!contact_count||contact_bad_material)error="character_contact_material";
        character.Destroy();
    }
    record("CHARACTER_CLEAN cycle=%u objects=%u spatial=%u steps=%I64u\n",number,ph_world->ObjectsNumber(),g_SpatialSpacePhysic->stat_objects,ph_world->m_steps_num);
    if(ph_world->ObjectsNumber()||g_SpatialSpacePhysic->stat_objects)error="character_cleanup";
    ph_world->Destroy();xr_delete(ph_world);ph_bind_static_geometry(NULL,NULL);
    ph_unbind_character_profile();xr_delete(g_SpatialSpacePhysic);
    return error;
}
