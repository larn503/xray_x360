// Whole original static R1 scene with the genuine SoC physical controller.
// Win32 builds the same physical owner/camera without compiling a renderer.
#include "../../xr_3da/xrGame/stdafx.h"
#include "../../xr_3da/xrGame/PHWorld.h"
#include "../../xr_3da/xrGame/PHRuntimeServices.h"
#include "../../xr_3da/xrGame/PHMovementControl.h"
#include "../../xr_3da/xrGame/PHActorCharacter.h"
#include "../../xr_3da/xrGame/ExtendedGeom.h"
#include "../../xr_3da/xrGame/GameMtlLib.h"
#include "../../xr_3da/xrGame/GameMtlLib_Cform_xbox.h"
#include "../../xr_3da/xrGame/game_base_space.h"
#include "../../xr_3da/xrGame/ActorCameraPosition.h"
#include "../../xr_3da/xrGame/CameraFirstEye.h"
#include "../../xr_3da/xrGame/xr_level_controller.h"
#include "../../xr_3da/xr_cform_stream_xbox.h"
#ifndef XR_PHYSICS_HOST_REFERENCE
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xr_runtime_depth_xbox.h"
#include "../../xr_3da/xrRender_R1/original_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/static_camera_input.h"
#include "../../xr_3da/ResourceManager.h"
#endif

CPHWorld* ph_world=NULL;
Flags32 psDeviceFlags={0};
static char journal[4194304];static u32 used=0,wraps=0,trimmed=0,string_cleans=0,stress_messages=0;
static bool interactive=false,hardware=false,journal_overflow=false,finalizing=false;
static u64 trim_ticks=0,trim_max_ticks=0;
static u64 erase_total=0,collect_total=0,erase_max=0,collect_max=0;
static u32 memory_before=0,memory_after=0;
static u32 sweep_requests=0,sweep_generation=0,sweep_slices=0,sweep_scanned=0,sweep_freed=0;
static u32 sweep_max_scan=0,sweep_live_checks=0;
static const shared_str* sweep_live=NULL;
static bool sweep_pending=false,sweep_active=false;
static u64 maintenance_frame=0,maintenance_max=0;
#ifdef XR_PHYSICS_HOST_REFERENCE
static const char* result_path="character_player.txt";
static const char* failure_path="character_failure.txt";
static void reference_error_dialog(bool before){if(before){FlushLog();ExitProcess(77);}}
#else
static const char* result_path="game:\\character_player.txt";
static const char* failure_path="game:\\character_failure.txt";
#endif
static void record(const char* format,...)
{
    char line[4096];va_list args;va_start(args,format);int size=_vsnprintf(line,sizeof(line)-1,format,args);va_end(args);
    if(size<0||size>=sizeof(line)-1){journal_overflow=true;return;}
    const u32 capacity=sizeof(journal)-(interactive&&!finalizing?65536:0);
    if(used+size>=capacity){
        if(!interactive||finalizing){journal_overflow=true;return;}
        used=0;++wraps; // Discard whole old rows in RAM, never periodic disk I/O.
    }
    CopyMemory(journal+used,line,size);used+=size;
}
static bool save_journal(const char* path)
{
    FILE* file=fopen(path,"wb");if(!file)return false;
    bool valid=fwrite(journal,1,used,file)==used;if(fclose(file))valid=false;return valid;
}
static void core_log(LPCSTR line)
{
    record("LOG %s\n",line);
#ifndef XR_PHYSICS_HOST_REFERENCE
    // Called under the real Core log lock, after push_back. No recursive Log.
    if(interactive&&!finalizing&&LogFile&&LogFile->size()>4096){
        const u64 begin=CPU::QPC();LogFile->erase(LogFile->begin(),LogFile->begin()+2048);trimmed+=2048;
        // Queue a real bounded sweep; never scan the whole string store here.
        ++sweep_requests;sweep_pending=true;
        const u64 elapsed=CPU::QPC()-begin,erase_cost=elapsed;
        trim_ticks+=elapsed;if(elapsed>trim_max_ticks)trim_max_ticks=elapsed;
        erase_total+=erase_cost;if(erase_cost>erase_max)erase_max=erase_cost;maintenance_frame+=elapsed;
        record("PLAYER_CORE_LOG_TRIM rows=2048 sweep_request=%u ticks=%I64u total_rows=%u\n",sweep_requests,elapsed,trimmed);
    }
#endif
    if(strstr(line,"XRAY FATAL"))save_journal(failure_path);
}
#ifndef XR_PHYSICS_HOST_REFERENCE
static void service_string_sweep()
{
    if(!interactive||finalizing||!sweep_pending)return;
    if(!sweep_active){sweep_generation=sweep_requests;sweep_active=true;}
    R_ASSERT(g_pStringContainer);u32 scanned=0,freed=0;const u64 begin=CPU::QPC();
    const bool complete=g_pStringContainer->clean_some(128,scanned,freed);
    const u64 elapsed=CPU::QPC()-begin;++sweep_slices;sweep_scanned+=scanned;sweep_freed+=freed;
    if(scanned>sweep_max_scan)sweep_max_scan=scanned;
    R_ASSERT(sweep_live);LPCSTR live=**sweep_live;R_ASSERT(live&&!strcmp(live,"PLAYER_DIAGNOSTIC_KEEPALIVE"));++sweep_live_checks;
    collect_total+=elapsed;if(elapsed>collect_max)collect_max=elapsed;maintenance_frame+=elapsed;
    R_ASSERT(scanned<=128);
    if(complete){
        ++string_cleans;sweep_active=false;sweep_pending=sweep_generation!=sweep_requests;
        record("PLAYER_STRING_SWEEP pass=%u generation=%u requests=%u slices=%u scanned=%u freed=%u pending=%u\n",string_cleans,sweep_generation,sweep_requests,sweep_slices,sweep_scanned,sweep_freed,sweep_pending?1:0);
    }
}
#endif
#include "character_control_fixture.h"
static void memory_sample(const char* stage)
{
    MEMORYSTATUS state;ZeroMemory(&state,sizeof(state));state.dwLength=sizeof(state);GlobalMemoryStatus(&state);
    if(!strcmp(stage,"before_graphics")||!strcmp(stage,"before_physics"))memory_before=state.dwAvailPhys;
    if(!strcmp(stage,"all_player_resources_released"))memory_after=state.dwAvailPhys;
    record("PLAYER_MEMORY stage=%s total=%u available=%u allocation_calls=%u\n",stage,state.dwTotalPhys,state.dwAvailPhys,Memory.stat_calls);
}
#ifndef XR_PHYSICS_HOST_REFERENCE
#include "character_player_capture.inl"
static void original_memory(const char* stage){memory_sample(stage);}
#include "../original_scene/original_viewer.inl"
#endif
static u32 contacts=0,bad_contacts=0;
static void contact_observer(bool& collide,bool first,dContact& contact,SGameMtl* a,SGameMtl* b)
{
    SGameMtl* actor=first?a:b;SGameMtl* surface=first?b:a;
    if(actor->GetID()!=90||GMLib.GetMaterialItByID(surface->GetID())==GMLib.LastMaterial()||!_valid(contact.geom.depth))++bad_contacts;
    if(collide)++contacts;
}
static CPHMovementControl* movement_owner=NULL;static CCameraFirstEye* camera_owner=NULL;
static actor_control_factors factors;static Fvector command;
static u32 normal_steps=0,auxiliary_steps=0,keys=0,jump_count=0,resize_count=0;
static bool in_auxiliary=false,jump_pending=false;static float jump_cooldown=0,jump_applied=0;
static void supply_command()
{
    if(!interactive)keys=(normal_steps>=400&&normal_steps<500)||(normal_steps>=1450&&normal_steps<1500)?1:0;
    // The shared arithmetic fixture uses bit 2 for crouch (bit 4 is climb).
    command=control_command(keys,movement_owner->BoxID()==2?2:0,camera_owner->GetWorldYaw(),factors);
    const bool grounded=movement_owner->Environment()!=CPHMovementControl::peInAir;
    jump_applied=jump_pending&&grounded&&jump_cooldown<=0?1.f:0.f;
    if(jump_applied){jump_cooldown=.3f;++jump_count;record("PLAYER_JUMP normal=%u world=%I64u box=%u environment=%u\n",normal_steps,ph_world->m_steps_num,movement_owner->BoxID(),u32(movement_owner->Environment()));}
    jump_pending=false;Fvector supplied=command;
    movement_owner->Calculate(supplied,camera_owner->vDirection,0,jump_applied,fixed_step,true);
}
static void completed_step(u32,u32)
{
    if(in_auxiliary){
        ++auxiliary_steps;Fvector foot;movement_owner->GetCharacterPosition(foot);
        record("PLAYER_AUXILIARY normal=%u world=%I64u auxiliary=%u position=%.9g,%.9g,%.9g\n",normal_steps,ph_world->m_steps_num,auxiliary_steps,foot.x,foot.y,foot.z);
        return; // Read-only: resolver owns its internal forces and commands.
    }
    ++normal_steps;Fvector foot,velocity;movement_owner->GetCharacterPosition(foot);movement_owner->GetCharacterVelocity(velocity);
    CPHActorCharacter& character=*static_cast<CPHActorCharacter*>(movement_owner->PHCharacter());
    Fvector wheel;wheel.set(0,0,0);float radius=0,top=-dInfinity;u32 spheres=0,shapes=0;
    for(int i=0;i<dSpaceGetNumGeoms(character.dSpace());++i){
        dGeomID geom=dSpaceGetGeom(character.dSpace(),i);dxGeomUserData* data=retrieveGeomUserData(geom);
        if(data&&data->b_static_colide){
            ++shapes;dReal bounds[6];dGeomGetAABB(geom,bounds);top=_max(top,bounds[3]);
            if(dGeomGetClass(geom)==dSphereClass){const dReal* p=dGeomGetPosition(geom);wheel.set(p[0],p[1],p[2]);radius=dGeomSphereGetRadius(geom);++spheres;}
        }
    }
    R_ASSERT(spheres==1&&shapes==3&&_valid(foot)&&_valid(velocity)&&_valid(top));
    record("PLAYER_STEP normal=%u world=%I64u auxiliary=%u position=%.9g,%.9g,%.9g velocity=%.9g,%.9g,%.9g command=%.9g,%.9g,%.9g wheel=%.9g,%.9g,%.9g radius=%.9g top=%.9g box=%u environment=%u jump=%.9g contacts=%u\n",
        normal_steps,ph_world->m_steps_num,auxiliary_steps,foot.x,foot.y,foot.z,velocity.x,velocity.y,velocity.z,command.x,command.y,command.z,wheel.x,wheel.y,wheel.z,radius,top,movement_owner->BoxID(),u32(movement_owner->Environment()),jump_applied,contacts);
    if(movement_owner->Environment()!=CPHMovementControl::peInAir)jump_cooldown-=fixed_step;
    if(!interactive&&normal_steps==900)jump_pending=true;
    supply_command();
}
static bool resize_character(bool crouch)
{
    const u32 target=crouch?2:0;if(movement_owner->BoxID()==target)return true;
    if(crouch&&movement_owner->Environment()==CPHMovementControl::peInAir)return false;
    Fvector before,after;movement_owner->GetCharacterPosition(before);
    const u64 first=ph_world->m_steps_num;const u32 aux_before=auxiliary_steps;
    in_auxiliary=true;const bool resized=movement_owner->ActivateBoxDynamic(target);in_auxiliary=false;
    movement_owner->GetCharacterPosition(after);++resize_count;
    record("PLAYER_RESIZE normal=%u target=%u success=%u box=%u auxiliary=%I64u before=%.9g,%.9g,%.9g after=%.9g,%.9g,%.9g\n",
        normal_steps,target,resized?1:0,movement_owner->BoxID(),ph_world->m_steps_num-first,before.x,before.y,before.z,after.x,after.y,after.z);
    R_ASSERT(ph_world->m_steps_num-first==auxiliary_steps-aux_before);
    supply_command();return resized;
}
static bool load_physics(CDB::MODEL& model,Fbox& bounds,const char*& error)
{
    IReader* input=FS.r_open("$scene_data$","gamemtl.xr");if(!input){error="material_open";return false;}
    bool valid=GMLib.LoadPhysics(*input,error);FS.r_close(input);if(!valid)return false;
    CStreamReader* stream=FS.rs_open("$level$","level.cform");if(!stream){error="cform_open";return false;}
    xr_xbox_cform::geometry source;error=xr_xbox_cform::load(*stream,source);FS.r_close(stream);if(error)return false;
    for(u32 i=0;i<source.tri_count;++i)if((source.tris[i].dummy>>16)>=27){error="cform_sector";return false;}
    if(!xr_xbox_cform::host_payload_layout()){error="cform_payload_layout";return false;}
    bounds=source.bounds;xr_xbox_cform::convert_payloads_for_model(source);u32 missing=0;
    if(!xr_xbox_cform_material::remap(source.tris,source.tri_count,missing)){error="cform_material";return false;}
    model.build(source.verts,source.vert_count,source.tris,source.tri_count);model.syncronize();
    record("PLAYER_PHYSICS_MODEL vertices=%u triangles=%u materials=%u memory=%u separate_from_render=1\n",model.get_verts_count(),model.get_tris_count(),GMLib.CountMaterial(),model.memory());return true;
}
static const char* player()
{
    interactive=FS.exist("$scene_data$","view_interactive.txt");hardware=FS.exist("$scene_data$","view_hardware.txt");
    if(hardware&&!interactive)return "hardware_requires_interactive";
#ifdef XR_PHYSICS_HOST_REFERENCE
    if(interactive||hardware)return "reference_is_automatic_only";
#endif
    string_path path;FS.update_path(path,"$scene_data$","player_runtime.ltx");CInifile runtime(path);u32 rate=runtime.r_u32("player","rate");
    if(rate!=30&&rate!=60&&rate!=120)return "invalid_rate";
    const bool log_stress=runtime.line_exist("player","log_stress")&&runtime.r_bool("player","log_stress");
    if(log_stress&&(!interactive||hardware))return "log_stress_requires_bounded_interactive";
    shared_str diagnostic_keepalive("PLAYER_DIAGNOSTIC_KEEPALIVE");sweep_live=&diagnostic_keepalive;
    char stress_payload[257];memset(stress_payload,'s',sizeof(stress_payload)-1);stress_payload[sizeof(stress_payload)-1]=0;
    record("PLAYER_LOG_STRESS_PROFILE enabled=%u messages_per_frame=4 payload_bytes=256 synthetic_diagnostics=1\n",log_stress?1:0);
    FS.update_path(path,"$game_config$","character_fixture.ltx");CInifile settings(path);R_ASSERT(!pSettings);pSettings=&settings;
    FS.update_path(path,"$scene_data$","character_spawn.ltx");CInifile spawn(path);const Fvector foot=spawn.r_fvector3("spawn","foot");
    FS.update_path(path,"$scene_data$","weather_indoor.ltx");CInifile weather(path);const float far_plane=weather.r_float("weather_indoor_01","far_plane");
    const char* error=NULL;bool valid=true,back_exit=false;CDB::MODEL model;Fbox bounds;
    record("PLAYER_PROFILE rate=%u interactive=%u hardware=%u frame_limit=%u periodic_log_writes=0\n",rate,interactive?1:0,hardware?1:0,hardware?0:interactive?3600:24*rate);
#ifndef XR_PHYSICS_HOST_REFERENCE
    xrRuntimeGraphics graphics;xrR1OriginalScene scene;memory_sample("before_graphics");
    valid=graphics.initialize(640,360,true)&&scene.initialize(graphics.device_handle(),640,360)&&scene.load()&&scene.load_queries()&&scene.load_glows()&&scene.enable_glow_drawing();
    if(!valid)error=scene.error()?scene.error():"graphics_or_scene";
    if(valid&&scene.far_plane()!=far_plane){valid=false;error="weather_far_plane";}memory_sample("render_loaded");
#else
    memory_sample("before_physics");
#endif
    if(valid)valid=load_physics(model,bounds,error);memory_sample("physics_model_loaded");
    u32 frames=0,captures=0,sector_mask=0,input_frames=0,connected=0;
    u64 physics_ticks=0,render_ticks=0,present_ticks=0,capture_ticks=0,manual_ticks=0,frame_ticks=0;
    if(valid){
        R_ASSERT(!g_SpatialSpacePhysic&&!ph_world);g_SpatialSpacePhysic=xr_new<ISpatial_DB>();g_SpatialSpacePhysic->initialize(bounds);
        ph_bind_character_profile(GAME_SINGLE,NULL);ph_world=xr_new<CPHWorld>();ph_bind_static_geometry(&model,&bounds);ph_world->Create();
        {
            CPHMovementControl movement(NULL);movement.AllocateCharacterObject(CPHMovementControl::actor);movement.Load("actor");
            Fvector center=settings.r_fvector3("actor","ph_box2_center");Fbox box;box.set(center,center);box.grow(settings.r_fvector3("actor","ph_box2_size"));movement.SetBox(2,box);
            movement.ActivateBox(0);movement.SetAirControlParam(settings.r_float("actor","air_control_param"));movement.SetJumpUpVelocity(settings.r_float("actor","jump_speed"));
            movement.SetMaterial(GMLib.GetMaterialIdx(settings.r_string("actor","material")));movement.SetPosition(foot);movement.CreateCharacter();movement.SetVelocity(Fvector().set(0,0,0));
            static_cast<CPHActorCharacter*>(movement.PHCharacter())->SetObjectContactCallback(contact_observer);
            CCameraFirstEye camera(NULL,0);camera.Load("actor_firsteye_cam");camera.f_fov=67.5f;camera.f_aspect=360.f/640.f;
            Fvector point=foot,noise;noise.set(0,0,0);point.y+=actor_camera_height(settings.r_float("actor","camera_height_factor"),movement.Box());camera.Update(point,noise);
            movement_owner=&movement;camera_owner=&camera;factors=control_factors(settings);supply_command();R_ASSERT(!physics_step_time_callback);physics_step_time_callback=completed_step;
            float previous_y=foot.y;double elapsed=0;u64 previous_tick=CPU::QPC();WORD previous_buttons=0;
            for(u32 frame=0;valid&&(hardware||frame<(interactive?3600:24*rate));++frame){
                const u64 frame_begin=CPU::QPC();float dt=1.f/float(rate);bool screenshot=false;u64 excluded_capture_ticks=0;maintenance_frame=0;
#ifndef XR_PHYSICS_HOST_REFERENCE
                if(interactive){
                    dt=float(double(frame_begin-previous_tick)/double(CPU::qpc_freq));clamp(dt,.001f,.1f);
                    XINPUT_STATE input;ZeroMemory(&input,sizeof(input));const DWORD status=XInputGetState(0,&input);
                    if(status==ERROR_SUCCESS)++connected;
                    const WORD buttons=input.Gamepad.wButtons;
                    if(buttons&XINPUT_GAMEPAD_BACK){back_exit=true;break;}
                    const float lx=xr_r1_camera_axis(input.Gamepad.sThumbLX,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE),ly=xr_r1_camera_axis(input.Gamepad.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
                    const float rx=xr_r1_camera_axis(input.Gamepad.sThumbRX,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE),ry=xr_r1_camera_axis(input.Gamepad.sThumbRY,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
                    keys=(ly>0?1:ly<0?2:0)|(lx<0?4:lx>0?8:0);
                    if(rx)camera.Move(rx>0?kRIGHT:kLEFT,_abs(rx)*1.5f*dt);
                    if(ry)camera.Move(ry>0?kDOWN:kUP,_abs(ry)*1.2f*dt);
                    jump_pending=!!((buttons&XINPUT_GAMEPAD_Y)&&!(previous_buttons&XINPUT_GAMEPAD_Y));
                    resize_character(!!(buttons&XINPUT_GAMEPAD_X));supply_command();
                    screenshot=!!((buttons&XINPUT_GAMEPAD_A)&&!(previous_buttons&XINPUT_GAMEPAD_A));
                    if(keys||rx||ry||buttons)++input_frames;previous_buttons=buttons;
                    record("PLAYER_INPUT frame=%u connected=%u packet=%u keys=%u buttons=%04x look=%.9g,%.9g dt=%.9g\n",frame,status==ERROR_SUCCESS?1:0,input.dwPacketNumber,keys,buttons,rx,ry,dt);
                }
                scene.set_frame_delta(dt);Device.dwTimeGlobal=interactive?u32(elapsed*1000):frame*1000/rate;
#else
                ph_reference_clock(dt,frame*1000/rate);
#endif
                previous_tick=frame_begin;elapsed+=dt;
                // Explicit diagnostic fixture, not player input or game state.
                // Real Msg/AddOne/str_container lifetimes run under live R1/PH.
                if(log_stress)for(u32 slot=0;slot<4;++slot){Msg("PLAYER_LOG_STRESS frame=%u slot=%u payload=%s",frame,slot,stress_payload);++stress_messages;}
                if(!interactive){
                    if(normal_steps>=1400&&normal_steps<1600&&movement.BoxID()!=2&&!resize_character(true)){valid=false;error="automatic_crouch";break;}
                    if(normal_steps>=1600&&movement.BoxID()!=0&&!resize_character(false)){valid=false;error="automatic_stand";break;}
                }
                u64 start=CPU::QPC();ph_world->OnFrame();physics_ticks+=CPU::QPC()-start;
                R_ASSERT(ph_world->m_steps_num==normal_steps+auxiliary_steps);
                Fvector physical,interpolated;movement.GetCharacterPosition(physical);movement.InterpolatePosition(interpolated);
                if(!interactive){if(frame>=rate*6&&frame<rate*13/2)camera.Move(kRIGHT,1.5f*dt);if(frame>=rate*13/2&&frame<rate*7)camera.Move(kLEFT,1.5f*dt);}
                const float height=actor_camera_height(settings.r_float("actor","camera_height_factor"),movement.Box());
                point.set(0,height,0);actor_camera_stair_position(point,dt,interpolated.y,movement.Environment()==CPHMovementControl::peOnGround,previous_y);point.add(interpolated);camera.Update(point,noise);
                xrXRC near_query;near_query.box_options(0);near_query.box_query(&model,camera.vPosition,Fvector().set(.2f,.2f,.2f));const u32 near_hits=near_query.r_count();const float near_plane=near_hits?.01f:.2f;
                record("PLAYER_FRAME frame=%u normal=%u auxiliary=%u residual=%.9g physical=%.9g,%.9g,%.9g interpolated=%.9g,%.9g,%.9g eye=%.9g,%.9g,%.9g direction=%.9g,%.9g,%.9g up=%.9g,%.9g,%.9g yaw=%.9g pitch=%.9g box=%u environment=%u height=%.9g near=%.9g near_hits=%u\n",
                    frame,normal_steps,auxiliary_steps,ph_world->m_frame_time,physical.x,physical.y,physical.z,interpolated.x,interpolated.y,interpolated.z,camera.vPosition.x,camera.vPosition.y,camera.vPosition.z,camera.vDirection.x,camera.vDirection.y,camera.vDirection.z,camera.vNormal.x,camera.vNormal.y,camera.vNormal.z,camera.yaw,camera.pitch,movement.BoxID(),u32(movement.Environment()),height,near_plane,near_hits);
#ifndef XR_PHYSICS_HOST_REFERENCE
                Fmatrix projection;projection.build_projection(deg2rad(camera.f_fov),camera.f_aspect,near_plane,far_plane);
                start=CPU::QPC();valid=graphics.clear(0xFF24231F)&&scene.render_detected_sector(camera.vPosition,camera.vDirection,camera.vNormal,projection);render_ticks+=CPU::QPC()-start;
                if(!valid){error=scene.error()?scene.error():"render_frame";break;}
                const u32 sector=scene.current_sector();if(sector<27)sector_mask|=1u<<sector;
                record("PLAYER_RENDER frame=%u sector=%u draws=%u near=%.9g far=%.9g fov=%.9g aspect=%.9g\n",frame,sector,RCache.stat.calls,near_plane,far_plane,camera.f_fov,camera.f_aspect);
                if(!interactive&&(frame+1==4*rate||frame+1==5*rate||frame+1==6*rate||frame+1==13*rate/2||frame+1==7*rate||frame+1==28*rate/3||frame+1==15*rate||frame+1==17*rate||frame+1==24*rate)){
                    start=CPU::QPC();valid=capture_frame(graphics,frame);capture_ticks+=CPU::QPC()-start;if(!valid){error="capture_frame";break;}++captures;memory_sample("capture_anchor");
                }
                if(screenshot){char name[64];sprintf_s(name,sizeof(name),"pad_%I64u",CPU::QPC());start=CPU::QPC();valid=save_original_image(graphics,name);const u64 cost=CPU::QPC()-start;manual_ticks+=cost;excluded_capture_ticks=cost;++captures;record("PLAYER_MANUAL_CAPTURE frame=%u saved=%u ticks=%I64u\n",frame,valid?1:0,cost);if(!valid){error="manual_capture";break;}}
                service_string_sweep();if(maintenance_frame>maintenance_max)maintenance_max=maintenance_frame;
                start=CPU::QPC();valid=graphics.present();present_ticks+=CPU::QPC()-start;if(!valid){error="present_frame";break;}
                previous_tick+=excluded_capture_ticks; // Exclude only measured manual capture time from play time.
#endif
                if(frame%240==0)memory_sample("periodic_ram_only");++frames;frame_ticks+=CPU::QPC()-frame_begin;
                if(journal_overflow){valid=false;error="journal_overflow";}
            }
            finalizing=true;physics_step_time_callback=NULL;movement_owner=NULL;camera_owner=NULL;movement.DestroyCharacter();
        }
        record("PLAYER_CHARACTER_RELEASE objects=%u spatial=%u updates=%u world_steps=%I64u normal=%u auxiliary=%u contacts=%u bad_contacts=%u\n",ph_world->ObjectsNumber(),g_SpatialSpacePhysic->stat_objects,ph_world->UpdateObjectsNumber(),ph_world->m_steps_num,normal_steps,auxiliary_steps,contacts,bad_contacts);
        if(ph_world->ObjectsNumber()||g_SpatialSpacePhysic->stat_objects||ph_world->UpdateObjectsNumber()||bad_contacts){valid=false;error="character_cleanup_or_contacts";}
        ph_world->Destroy();xr_delete(ph_world);ph_bind_static_geometry(NULL,NULL);ph_unbind_character_profile();xr_delete(g_SpatialSpacePhysic);
    }
    finalizing=true;memory_sample("world_released_model_retained");
#ifndef XR_PHYSICS_HOST_REFERENCE
    valid=scene.shutdown()&&valid;valid=graphics.shutdown()&&valid;memory_sample("render_released_model_retained");
#endif
    GMLib.UnloadPhysics();pSettings=NULL;
    record("PLAYER_SUMMARY frames=%u captures=%u normal=%u auxiliary=%u jumps=%u resizes=%u sector_mask=%08x input_frames=%u connected=%u back_exit=%u physics_ticks=%I64u render_ticks=%I64u present_ticks=%I64u capture_ticks=%I64u manual_ticks=%I64u frame_ticks=%I64u qpc_freq=%I64u wraps=%u trimmed=%u trim_ticks=%I64u material_count=%u world_null=%u\n",
        frames,captures,normal_steps,auxiliary_steps,jump_count,resize_count,sector_mask,input_frames,connected,back_exit?1:0,physics_ticks,render_ticks,present_ticks,capture_ticks,manual_ticks,frame_ticks,CPU::qpc_freq,wraps,trimmed,trim_ticks,GMLib.CountMaterial(),ph_world?0:1);
    if(valid&&!interactive&&(frames!=24*rate||normal_steps!=2400||jump_count!=1||resize_count!=2)){valid=false;error="automatic_counts";}
    sweep_live=NULL;return valid?NULL:(error?error:"player_cleanup");
}
int __cdecl main()
{
#ifdef XR_PHYSICS_HOST_REFERENCE
    Core._initialize("xray_character_player",core_log,TRUE,"runtime_fs.ltx");Debug.set_on_dialog(reference_error_dialog);
#else
    Core._initialize("xray_character_player",core_log,TRUE,"game:\\runtime_fs.ltx");
#endif
    const char* error=NULL;
#ifndef XR_PHYSICS_HOST_REFERENCE
    if(FS.exist("$scene_data$","render_regression.txt")){if(!probe_original_viewer())error="original_render_regression";}
    else
#endif
    error=player();
    memory_sample("all_player_resources_released");ph_frame_registry(false).R.clear_and_free();ph_frame_registry(true).R.clear_and_free();Core._destroy();
#ifdef XR_PHYSICS_HOST_REFERENCE
    const bool cleared=!xr_FS&&!xr_EFS&&!g_pStringContainer&&!g_pSharedMemoryContainer;
#else
    const bool cleared=!mem_initialized&&!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer;
#endif
    record("CORE_STOPPED cleared=%u\n",cleared?1:0);record("PLAYER_LOG_LIFETIME string_cleans=%u trimmed=%u trim_ticks=%I64u trim_max_ticks=%I64u qpc_freq=%I64u wraps=%u bytes=%u final_reserve=65536 stress_messages=%u memory_before=%u memory_after=%u\n",string_cleans,trimmed,trim_ticks,trim_max_ticks,CPU::qpc_freq,wraps,used,stress_messages,memory_before,memory_after);
    record("PLAYER_LOG_COMPONENTS erase_total=%I64u collect_total=%I64u erase_max=%I64u collect_max=%I64u qpc_freq=%I64u\n",erase_total,collect_total,erase_max,collect_max,CPU::qpc_freq);
    record("PLAYER_LOG_SLICES protocol=2 quota=128 requests=%u passes=%u slices=%u scanned=%u freed=%u max_scan=%u live_checks=%u pending=%u max_frame_ticks=%I64u qpc_freq=%I64u\n",sweep_requests,string_cleans,sweep_slices,sweep_scanned,sweep_freed,sweep_max_scan,sweep_live_checks,sweep_pending?1:0,maintenance_max,CPU::qpc_freq);
    record("CHARACTER_PLAYER %s reason=%s journal_overflow=%u wraps=%u trimmed=%u\n",!error&&cleared&&!journal_overflow?"PASS":"FAIL",error?error:"none",journal_overflow?1:0,wraps,trimmed);
    const bool saved=save_journal(result_path);return saved?(!error&&cleared&&!journal_overflow?0:7):8;
}
