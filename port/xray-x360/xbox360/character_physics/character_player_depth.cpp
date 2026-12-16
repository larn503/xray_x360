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
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xr_runtime_depth_xbox.h"
#include "../../xr_3da/xrRender_R1/original_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
#include "../../xr_3da/ResourceManager.h"

CPHWorld* ph_world=NULL;
Flags32 psDeviceFlags={0};
static char journal[4194304];static u32 used=0;
static void record(const char* format,...)
{
    va_list args;va_start(args,format);int length=_vsnprintf(journal+used,sizeof(journal)-used-1,format,args);va_end(args);
    R_ASSERT(length>=0);used+=length;
}
static bool save_journal(const char* path)
{
    HANDLE file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD written=0;const bool valid=WriteFile(file,journal,used,&written,NULL)&&written==used&&FlushFileBuffers(file);
    CloseHandle(file);return valid;
}
static void core_log(LPCSTR line)
{
    record("LOG %s\n",line);
    if(strstr(line,"XRAY FATAL"))save_journal("game:\\character_failure.txt");
}
#include "character_control_fixture.h"
static void memory_sample(const char* stage)
{
    MEMORYSTATUS status;ZeroMemory(&status,sizeof(status));status.dwLength=sizeof(status);GlobalMemoryStatus(&status);
    record("PLAYER_MEMORY stage=%s total=%u available=%u allocation_calls=%u\n",stage,status.dwTotalPhys,status.dwAvailPhys,Memory.stat_calls);
}
static void write_le32(u8* out,u32 value)
{
    for(u32 i=0;i<4;++i){out[i]=u8(value&0xffu);value>>=8;}
}
static bool capture_frame(xrRuntimeGraphics& graphics,u32 frame)
{
    D3DVIEWPORT9 viewport;ZeroMemory(&viewport,sizeof(viewport));graphics.device_handle()->GetViewport(&viewport);
    DWORD half_pixel=0,depth_bias=0,slope_bias=0;
    graphics.device_handle()->GetRenderState(D3DRS_HALFPIXELOFFSET,&half_pixel);
    graphics.device_handle()->GetRenderState(D3DRS_DEPTHBIAS,&depth_bias);
    graphics.device_handle()->GetRenderState(D3DRS_SLOPESCALEDEPTHBIAS,&slope_bias);
    record("PLAYER_RASTER_STATE frame=%u half_pixel=%u viewport=%u,%u,%u,%u zmin=%.9g zmax=%.9g depth_bias=%08x slope_bias=%08x\n",
        frame,half_pixel,viewport.X,viewport.Y,viewport.Width,viewport.Height,viewport.MinZ,viewport.MaxZ,depth_bias,slope_bias);
    const u32 width=640,height=360;DWORD* pixels=xr_alloc<DWORD>(width*height);
    if(!pixels)return false;
    bool valid=graphics.capture(pixels,width*height);char path[128];
    sprintf_s(path,sizeof(path),"game:\\captures\\bridge_frame%04u.bmp",frame);
    HANDLE file=valid?CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL):INVALID_HANDLE_VALUE;
    valid=valid&&file!=INVALID_HANDLE_VALUE;
    u8 header[54]={0};header[0]='B';header[1]='M';write_le32(header+2,54+width*height*4);write_le32(header+10,54);
    write_le32(header+14,40);write_le32(header+18,width);write_le32(header+22,0u-height);header[26]=1;header[28]=32;write_le32(header+34,width*height*4);
    DWORD written=0;
    if(valid)valid=WriteFile(file,header,54,&written,NULL)&&written==54;
    u8 row[width*4];
    for(u32 y=0;valid&&y<height;++y){
        for(u32 x=0;x<width;++x)write_le32(row+4*x,pixels[y*width+x]);
        valid=WriteFile(file,row,sizeof(row),&written,NULL)&&written==sizeof(row);
    }
    if(file!=INVALID_HANDLE_VALUE){valid=FlushFileBuffers(file)&&valid;valid=CloseHandle(file)&&valid;}
    const u32 color_before=valid?crc32(pixels,width*height*4):0;HRESULT depth_error=S_OK;ULONG depth_refs=0;
    if(valid)valid=xr_runtime_capture_depth(graphics.device_handle(),width,height,pixels,width*height,depth_error,depth_refs);
    if(valid){
        sprintf_s(path,sizeof(path),"game:\\captures\\bridge_frame%04u.depth",frame);
        file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);valid=file!=INVALID_HANDLE_VALUE;
        u8 depth_header[24]={0};CopyMemory(depth_header,"XRDP",4);write_le32(depth_header+4,1);write_le32(depth_header+8,width);write_le32(depth_header+12,height);write_le32(depth_header+16,frame);write_le32(depth_header+20,24);
        if(valid)valid=WriteFile(file,depth_header,24,&written,NULL)&&written==24;
        for(u32 y=0;valid&&y<height;++y){for(u32 x=0;x<width;++x)write_le32(row+4*x,pixels[y*width+x]);valid=WriteFile(file,row,sizeof(row),&written,NULL)&&written==sizeof(row);}
        if(file!=INVALID_HANDLE_VALUE){valid=FlushFileBuffers(file)&&valid;valid=CloseHandle(file)&&valid;}
    }
    u32 color_after=0;if(valid){valid=graphics.capture(pixels,width*height);if(valid)color_after=crc32(pixels,width*height*4);}
    record("PLAYER_DEPTH_CAPTURE frame=%u saved=%u api=%08x refs=%u color_before=%08x color_after=%08x\n",frame,valid?1:0,depth_error,depth_refs,color_before,color_after);
    valid=valid&&color_before==color_after;
    xr_free(pixels);record("PLAYER_CAPTURE frame=%u saved=%u\n",frame,valid?1:0);return valid;
}
static u32 contact_count=0,bad_contacts=0;
static void contact_observer(bool& collide,bool first,dContact& contact,SGameMtl* a,SGameMtl* b)
{
    SGameMtl* actor=first?a:b;SGameMtl* surface=first?b:a;
    if(actor->GetID()!=90||GMLib.GetMaterialItByID(surface->GetID())==GMLib.LastMaterial()||!_valid(contact.geom.depth))++bad_contacts;
    if(collide)++contact_count;
}
static CPHMovementControl* active_movement=NULL;
static CCameraFirstEye* active_camera=NULL;
static actor_control_factors factors;
static u32 ordinary_steps=0;
static dGeomID active_wheel=NULL;
static Fvector active_command;
static void supply_command()
{
    const u32 keys=ordinary_steps>=400&&ordinary_steps<500?1:0;
    active_command=control_command(keys,0,active_camera->GetWorldYaw(),factors);
    Fvector supplied=active_command;
    active_movement->Calculate(supplied,active_camera->vDirection,0,0,fixed_step,true);
}
static void completed_step(u32,u32)
{
    ++ordinary_steps;
    Fvector foot,velocity;active_movement->GetCharacterPosition(foot);active_movement->GetCharacterVelocity(velocity);
    const dReal* wheel=dGeomGetPosition(active_wheel);
    record("PLAYER_STEP step=%u position=%.9g,%.9g,%.9g velocity=%.9g,%.9g,%.9g command=%.9g,%.9g,%.9g wheel=%.9g,%.9g,%.9g contacts=%u\n",
        ordinary_steps,foot.x,foot.y,foot.z,velocity.x,velocity.y,velocity.z,active_command.x,active_command.y,active_command.z,wheel[0],wheel[1],wheel[2],contact_count);
    R_ASSERT(_valid(foot)&&_valid(velocity));supply_command();
}
static bool load_physics(CDB::MODEL& model,Fbox& bounds,const char*& error)
{
    IReader* materials=FS.r_open("$scene_data$","gamemtl.xr");if(!materials){error="material_open";return false;}
    bool valid=GMLib.LoadPhysics(*materials,error);FS.r_close(materials);if(!valid)return false;
    CStreamReader* stream=FS.rs_open("$level$","level.cform");if(!stream){error="cform_open";return false;}
    xr_xbox_cform::geometry geometry;error=xr_xbox_cform::load(*stream,geometry);FS.r_close(stream);if(error)return false;
    for(u32 i=0;i<geometry.tri_count;++i)if((geometry.tris[i].dummy>>16)>=27){error="cform_sector";return false;}
    if(!xr_xbox_cform::host_payload_layout()){error="cform_payload_layout";return false;}
    bounds=geometry.bounds;xr_xbox_cform::convert_payloads_for_model(geometry);u32 missing=0;
    if(!xr_xbox_cform_material::remap(geometry.tris,geometry.tri_count,missing)){error="cform_material";return false;}
    model.build(geometry.verts,geometry.vert_count,geometry.tris,geometry.tri_count);model.syncronize();
    record("PLAYER_PHYSICS_MODEL vertices=%u triangles=%u materials=%u memory=%u separate_from_render=1\n",
        model.get_verts_count(),model.get_tris_count(),GMLib.CountMaterial(),model.memory());
    return true;
}
static const char* bridge()
{
    if(FS.exist("$scene_data$","view_interactive.txt")||FS.exist("$scene_data$","view_hardware.txt"))return "interactive_bridge_not_implemented";
    string_path config;FS.update_path(config,"$game_config$","character_fixture.ltx");CInifile settings(config);R_ASSERT(!pSettings);pSettings=&settings;
    FS.update_path(config,"$scene_data$","character_spawn.ltx");CInifile spawn(config);const Fvector foot=spawn.r_fvector3("spawn","foot");
    const char* error=NULL;bool valid=true;CDB::MODEL model;Fbox bounds;
    xrRuntimeGraphics graphics;xrR1OriginalScene scene;
    memory_sample("before_graphics");
    valid=graphics.initialize(640,360,true)&&scene.initialize(graphics.device_handle(),640,360)&&scene.load()&&scene.load_queries()&&scene.load_glows()&&scene.enable_glow_drawing();
    memory_sample("render_loaded");if(!valid)error=scene.error()?scene.error():"graphics_or_scene";
    if(valid)valid=load_physics(model,bounds,error);memory_sample("physics_model_loaded");
    u32 frames=0,captures=0,sector_mask=0;u64 physics_ticks=0,render_ticks=0,present_ticks=0,capture_ticks=0;
    if(valid){
        R_ASSERT(!g_SpatialSpacePhysic&&!ph_world);g_SpatialSpacePhysic=xr_new<ISpatial_DB>();g_SpatialSpacePhysic->initialize(bounds);
        ph_bind_character_profile(GAME_SINGLE,NULL);ph_world=xr_new<CPHWorld>();ph_bind_static_geometry(&model,&bounds);ph_world->Create();
        {
            CPHMovementControl movement(NULL);movement.AllocateCharacterObject(CPHMovementControl::actor);movement.Load("actor");
            Fvector half=settings.r_fvector3("actor","ph_box2_size"),center=settings.r_fvector3("actor","ph_box2_center");Fbox box;box.set(center,center);box.grow(half);movement.SetBox(2,box);
            movement.ActivateBox(0);movement.SetAirControlParam(settings.r_float("actor","air_control_param"));movement.SetJumpUpVelocity(settings.r_float("actor","jump_speed"));
            movement.SetMaterial(GMLib.GetMaterialIdx(settings.r_string("actor","material")));movement.SetPosition(foot);movement.CreateCharacter();movement.SetVelocity(Fvector().set(0,0,0));
            CPHActorCharacter& character=*static_cast<CPHActorCharacter*>(movement.PHCharacter());character.SetObjectContactCallback(contact_observer);
            active_wheel=NULL;u32 spheres=0;
            for(int i=0;i<dSpaceGetNumGeoms(character.dSpace());++i){dGeomID geom=dSpaceGetGeom(character.dSpace(),i);dxGeomUserData* data=retrieveGeomUserData(geom);if(data&&data->b_static_colide&&dGeomGetClass(geom)==dSphereClass){active_wheel=geom;++spheres;}}
            R_ASSERT(active_wheel&&spheres==1);
            CCameraFirstEye camera(NULL,0);camera.Load("actor_firsteye_cam");camera.f_fov=67.5f;camera.f_aspect=360.f/640.f;
            const float height=actor_camera_height(settings.r_float("actor","camera_height_factor"),movement.Box());Fvector point=foot;point.y+=height;Fvector noise;noise.set(0,0,0);camera.Update(point,noise);
            active_movement=&movement;active_camera=&camera;factors=control_factors(settings);supply_command();R_ASSERT(!physics_step_time_callback);physics_step_time_callback=completed_step;
            record("PLAYER_PROJECTION near=0.2 far=%.9g fov=67.5 aspect=0.5625\n",scene.far_plane());
            Fmatrix projection;projection.build_projection(deg2rad(camera.f_fov),camera.f_aspect,.2f,scene.far_plane());float previous_y=foot.y;
            memory_sample("character_created");
            for(u32 frame=0;frame<1440&&valid;++frame){
                const float dt=1.f/60.f;scene.set_frame_delta(dt);Device.dwTimeGlobal=frame*1000/60;
                u64 start=CPU::QPC();ph_world->OnFrame();physics_ticks+=CPU::QPC()-start;
                Fvector physical,interpolated;movement.GetCharacterPosition(physical);movement.InterpolatePosition(interpolated);
                if(frame>=360&&frame<390)camera.Move(kRIGHT,1.5f*dt);
                if(frame>=390&&frame<420)camera.Move(kLEFT,1.5f*dt);
                point.set(0,height,0);actor_camera_stair_position(point,dt,interpolated.y,movement.Environment()==CPHMovementControl::peOnGround,previous_y);point.add(interpolated);camera.Update(point,noise);
                start=CPU::QPC();valid=graphics.clear(0xFF24231F)&&scene.render_detected_sector(camera.vPosition,camera.vDirection,camera.vNormal,projection);render_ticks+=CPU::QPC()-start;
                if(!valid){error=scene.error()?scene.error():"render_frame";break;}
                const u32 sector=scene.current_sector();if(sector<27)sector_mask|=1u<<sector;
                record("PLAYER_FRAME frame=%u steps=%u residual=%.9g physical=%.9g,%.9g,%.9g interpolated=%.9g,%.9g,%.9g eye=%.9g,%.9g,%.9g direction=%.9g,%.9g,%.9g up=%.9g,%.9g,%.9g yaw=%.9g sector=%u draws=%u\n",
                    frame,ordinary_steps,ph_world->m_frame_time,physical.x,physical.y,physical.z,interpolated.x,interpolated.y,interpolated.z,
                    camera.vPosition.x,camera.vPosition.y,camera.vPosition.z,camera.vDirection.x,camera.vDirection.y,camera.vDirection.z,camera.vNormal.x,camera.vNormal.y,camera.vNormal.z,camera.yaw,sector,RCache.stat.calls);
                if(frame==239||frame==299||frame==359||frame==389||frame==419||frame==1439){
                    start=CPU::QPC();valid=capture_frame(graphics,frame);capture_ticks+=CPU::QPC()-start;if(!valid){error="capture_frame";break;}++captures;memory_sample("capture_anchor");
                }
                start=CPU::QPC();valid=graphics.present();present_ticks+=CPU::QPC()-start;if(!valid){error="present_frame";break;}++frames;
            }
            physics_step_time_callback=NULL;active_movement=NULL;active_camera=NULL;active_wheel=NULL;movement.DestroyCharacter();
        }
        record("PLAYER_CHARACTER_RELEASE objects=%u spatial=%u updates=%u world_steps=%I64u ordinary=%u contacts=%u bad_contacts=%u\n",
            ph_world->ObjectsNumber(),g_SpatialSpacePhysic->stat_objects,ph_world->UpdateObjectsNumber(),ph_world->m_steps_num,ordinary_steps,contact_count,bad_contacts);
        if(ph_world->ObjectsNumber()||g_SpatialSpacePhysic->stat_objects||ph_world->UpdateObjectsNumber()||bad_contacts){valid=false;error="character_cleanup_or_contacts";}
        ph_world->Destroy();xr_delete(ph_world);ph_bind_static_geometry(NULL,NULL);ph_unbind_character_profile();xr_delete(g_SpatialSpacePhysic);
    }
    memory_sample("world_released_model_retained");valid=scene.shutdown()&&valid;valid=graphics.shutdown()&&valid;memory_sample("render_released_model_retained");GMLib.UnloadPhysics();pSettings=NULL;
    record("PLAYER_DEPTH_BRIDGE_SUMMARY frames=%u captures=%u steps=%u sector_mask=%08x physics_ticks=%I64u render_ticks=%I64u present_ticks=%I64u capture_ticks=%I64u qpc_freq=%I64u material_count=%u world_null=%u\n",
        frames,captures,ordinary_steps,sector_mask,physics_ticks,render_ticks,present_ticks,capture_ticks,CPU::qpc_freq,GMLib.CountMaterial(),ph_world?0:1);
    if(valid&&(frames!=1440||captures!=6||ordinary_steps!=2400)){valid=false;error="bridge_frame_step_counts";}
    return valid?NULL:(error?error:"bridge_cleanup");
}
int __cdecl main()
{
    Core._initialize("xray_character_bridge",core_log,TRUE,"game:\\runtime_fs.ltx");
    const char* error=bridge();memory_sample("all_bridge_resources_released");Core._destroy();const bool cleared=!mem_initialized&&!xr_FS&&!xr_EFS&&!LogFile;
    record("CORE_STOPPED cleared=%u\n",cleared?1:0);
    record("PLAYER_DEPTH_BRIDGE %s reason=%s full_walking_tested=0\n",!error&&cleared?"PASS":"FAIL",error?error:"none");
    const bool saved=save_journal("game:\\character_player_depth.txt");return saved?(!error&&cleared?0:7):8;
}
