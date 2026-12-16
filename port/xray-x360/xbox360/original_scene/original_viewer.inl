// Free camera / deterministic route for the genuine original static scene.
#include "original_camera_flight.h"
namespace {
    struct original_camera_pose { Fvector position,direction;float fov; };
    void original_camera_between(const original_camera_pose& a,const original_camera_pose& b,float part,
        Fvector& position,Fvector& direction,float& fov)
    {
        if (part>=1) { position=b.position;direction=b.direction;fov=b.fov;return; }
        fov=a.fov+(b.fov-a.fov)*part;
        position.lerp(a.position,b.position,part);
        const float heading_a=atan2f(a.direction.x,a.direction.z),heading_b=atan2f(b.direction.x,b.direction.z);
        float delta=heading_b-heading_a;
        while (delta>PI) delta-=PI_MUL_2;while (delta<-PI) delta+=PI_MUL_2;
        const float heading=heading_a+delta*part;
        const float pitch=asinf(a.direction.y)+(asinf(b.direction.y)-asinf(a.direction.y))*part;
        direction.set(_sin(heading)*_cos(pitch),_sin(pitch),_cos(heading)*_cos(pitch));direction.normalize();
    }
}
static bool probe_original_viewer()
{
    const bool interactive=FS.exist("$scene_data$","view_interactive.txt");
    const bool glows=FS.exist("$scene_data$","glows_draw_probe.txt");
    const bool hardware=FS.exist("$scene_data$","view_hardware.txt");
    const bool quiet_log=hardware && FS.exist("$scene_data$","view_quiet_log.txt");
    if (hardware && !interactive) { Msg("R1_ORIGINAL_VIEWER_FAILED reason=hardware_requires_interactive");return false; }
    if (hardware) {
        Msg("R1_ORIGINAL_VIEWER_PROFILE hardware=1 frame_limit=none periodic_captures=0 screenshot_button=A trace_flush_frames=%u",quiet_log?0:600);
        if (!quiet_log) FlushLog();
    }
    if (!xr_original_camera_flight_test()) { Msg("R1_ORIGINAL_FLIGHT_AXES FAIL");return false; }
    Msg("R1_ORIGINAL_FLIGHT_AXES PASS yaw_pitch_relative=1");
    xrRuntimeGraphics graphics;xrR1OriginalScene scene;
    original_memory("before_viewer");
    u64 stamp=CPU::QPC();
    bool valid=graphics.initialize(640,360,true) && scene.initialize(graphics.device_handle(),640,360);
    Msg("R1_ORIGINAL_LOAD_TIMING stage=graphics ticks=%I64u qpc_freq=%I64u",CPU::QPC()-stamp,CPU::qpc_freq);
    if (hardware && !quiet_log) FlushLog();
    stamp=CPU::QPC();
    if (valid) valid=scene.load();
    Msg("R1_ORIGINAL_LOAD_TIMING stage=scene ticks=%I64u qpc_freq=%I64u",CPU::QPC()-stamp,CPU::qpc_freq);
    if (hardware && !quiet_log) FlushLog();
    original_memory("viewer_geometry_loaded");stamp=CPU::QPC();
    if (valid) valid=scene.load_queries();
    if (valid && glows) valid=scene.load_glows() && scene.enable_glow_drawing();
    Msg("R1_ORIGINAL_LOAD_TIMING stage=queries ticks=%I64u qpc_freq=%I64u",CPU::QPC()-stamp,CPU::qpc_freq);
    original_memory("viewer_queries_loaded");
    if (hardware && !quiet_log) FlushLog();
    unsigned frames=0,captures=0,sector_mask=0,input_frames=0,connected=0,segments_done=0;
    bool away=false,back_exit=false,moved=false,looked=false,reset=false;
    u64 frame_ticks=0,render_ticks=0,present_ticks=0,capture_ticks=0;
    if (valid) {
        CInifile route("game:\\source\\camera_route.ltx");
        const unsigned count=route.r_u32("route","segments"),dwell=route.r_u32("route","frames_per_segment"),
            transition=route.r_u32("route","transition_frames");
        xr_vector<original_camera_pose> poses;
        valid=count>=3 && count<=128 && dwell>=2 && dwell<=120 && transition>=1 && transition<dwell;
        if (valid) {
            poses.resize(count);
            for (unsigned i=0;i<count;++i) {
                char section[32];sprintf_s(section,sizeof(section),"camera%u",i);
                poses[i].position=route.r_fvector3(section,"position");poses[i].direction=route.r_fvector3(section,"direction");
                poses[i].fov=PI/3;
                if (route.line_exist(section,"fov_degrees")) {
                    const float degrees=route.r_float(section,"fov_degrees");
                    if (!(degrees>=5 && degrees<=120)) { valid=false;break; }
                    poses[i].fov=degrees*(PI/180.f);
                }
                const float length=poses[i].direction.square_magnitude(),extent=poses[i].position.square_magnitude();
                if (!(length>EPS_S && length<flt_max && extent<flt_max)) { valid=false;break; }
                poses[i].direction.normalize();
            }
        }
        if (!valid) Msg("R1_ORIGINAL_VIEWER_FAILED reason=route_config");
        Fmatrix projection;projection.build_projection(PI/3,360.f/640.f,.2f,scene.far_plane());
        float projection_fov=PI/3;
        Fvector eye,direction,up;up.set(0,1,0);eye=valid?poses[0].position:up;
        float yaw=0,pitch=valid?asinf(poses[0].direction.y):0;
        const unsigned limit=interactive?3600:count*dwell;
        WORD previous_buttons=0;
        u64 previous=CPU::QPC();
        for (unsigned frame=0;valid && (hardware || frame<limit);++frame) {
            const u64 begin=CPU::QPC();
            float dt=interactive?float(double(begin-previous)/double(CPU::qpc_freq)):1.f/60.f;
            previous=begin;clamp(dt,.001f,.1f);
            const unsigned segment=interactive?0:frame/dwell,local=frame%dwell;
            float fov=projection_fov;
            if (!interactive) original_camera_between(poses[segment?segment-1:0],poses[segment],
                _min(float(local+1)/float(transition),1.f),eye,direction,fov);
            if (fov!=projection_fov) {
                projection.build_projection(fov,360.f/640.f,.2f,scene.far_plane());projection_fov=fov;
            }
            XINPUT_STATE input;ZeroMemory(&input,sizeof(input));
            const DWORD input_result=XInputGetState(0,&input);
            const char* input_capture=NULL;
            bool screenshot=false;
            if (input_result==ERROR_SUCCESS) ++connected;
            if (interactive) {
                const float lx=xr_r1_camera_axis(input.Gamepad.sThumbLX,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE),
                    ly=xr_r1_camera_axis(input.Gamepad.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE),
                    rx=xr_r1_camera_axis(input.Gamepad.sThumbRX,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE),
                    ry=xr_r1_camera_axis(input.Gamepad.sThumbRY,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
                yaw+=rx*dt*1.5f;pitch+=ry*dt*1.2f;clamp(pitch,-1.4f,1.4f);
                Fvector ground=poses[0].direction;ground.y=0;ground.normalize_safe();
                const xr_r1_camera_ground_basis basis=xr_r1_camera_ground_axes(ground.x,ground.z,_sin(yaw),_cos(yaw));
                const xr_original_flight_velocity velocity=xr_original_camera_flight(
                    basis.forward_x,basis.forward_z,basis.right_x,basis.right_z,_sin(pitch),_cos(pitch),lx,ly);
                eye.x+=velocity.x*dt*3;eye.y+=velocity.y*dt*3;eye.z+=velocity.z*dt*3;
                if (input.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_UP) eye.y+=dt*3;
                if (input.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_DOWN) eye.y-=dt*3;
                if ((lx||ly) && !moved) { moved=true;input_capture="input_move"; }
                if ((rx||ry) && !looked) { looked=true;input_capture="input_look"; }
                if (input.Gamepad.wButtons&XINPUT_GAMEPAD_B) {
                    eye=poses[0].position;yaw=0;pitch=asinf(poses[0].direction.y);
                    if (!reset) { reset=true;input_capture="input_reset"; }
                }
                if (lx||ly||rx||ry||input.Gamepad.wButtons) ++input_frames;
                if (input.Gamepad.wButtons&XINPUT_GAMEPAD_BACK) { back_exit=true;break; }
                screenshot=hardware && (input.Gamepad.wButtons&XINPUT_GAMEPAD_A) && !(previous_buttons&XINPUT_GAMEPAD_A);
                previous_buttons=input.Gamepad.wButtons;
                const xr_r1_camera_ground_basis view_basis=xr_r1_camera_ground_axes(ground.x,ground.z,_sin(yaw),_cos(yaw));
                direction.set(view_basis.forward_x*_cos(pitch),_sin(pitch),view_basis.forward_z*_cos(pitch));direction.normalize();
            }
            scene.set_frame_delta(dt);
            stamp=CPU::QPC();
            if (!graphics.clear(0xFF24231F) || !scene.render_detected_sector(eye,direction,up,projection)) { valid=false;break; }
            render_ticks+=CPU::QPC()-stamp;
            const unsigned sector=scene.current_sector();if (sector<27) sector_mask|=1u<<sector;
            if ((!interactive && local==dwell-1) || (interactive && frame%(hardware?600:120)==0)) {
                Msg("R1_ORIGINAL_ROUTE_CAMERA segment=%u frame=%u sector=%u near_hits=%u draws=%u eye=%.9g,%.9g,%.9g direction=%.9g,%.9g,%.9g fov=%.9g",
                    segment,frame,sector,scene.near_portal_hits(),RCache.stat.calls,eye.x,eye.y,eye.z,direction.x,direction.y,direction.z,fov);
                if (!hardware) {
                    char name[32];if (segment<3) sprintf_s(name,sizeof(name),"original_pose%u",segment);
                    else sprintf_s(name,sizeof(name),"route_segment%u",segment);
                    DWORD pixel=0;stamp=CPU::QPC();valid=save_original_image(graphics,name,&pixel);capture_ticks+=CPU::QPC()-stamp;
                    if (!valid) break;++captures;
                    if (!interactive) {
                        ++segments_done;
                        if (segment==count-1) {
                            away=RCache.stat.calls==0 && pixel==0xFF24231F;
                            Msg("R1_ORIGINAL_VIEWER_AWAY %s calls=%u pixel=%08x",away?"PASS":"FAIL",RCache.stat.calls,pixel);
                            valid=away;if (!valid) break;
                        }
                    }
                }
                original_memory("viewer_route_anchor");
                if (hardware && !quiet_log) FlushLog();
            }
            if (input_capture) {
                Msg("R1_ORIGINAL_VIEWER_INPUT name=%s frame=%u eye=%.9g,%.9g,%.9g yaw=%.9g pitch=%.9g packet=%u",
                    input_capture,frame,eye.x,eye.y,eye.z,yaw,pitch,input.dwPacketNumber);
                if (!hardware) {
                    stamp=CPU::QPC();valid=save_original_image(graphics,input_capture);capture_ticks+=CPU::QPC()-stamp;
                    if (!valid) break;++captures;
                }
            }
            if (screenshot) {
                char name[40];sprintf_s(name,sizeof(name),"pad_%I64u",CPU::QPC());
                stamp=CPU::QPC();const bool saved=save_original_image(graphics,name);capture_ticks+=CPU::QPC()-stamp;
                if (saved) ++captures;
                Msg("R1_ORIGINAL_HARDWARE_CAPTURE %s name=%s frame=%u",saved?"PASS":"FAIL",name,frame);
                if (!quiet_log) FlushLog();
            }
            stamp=CPU::QPC();if (!graphics.present()) { valid=false;break; }
            present_ticks+=CPU::QPC()-stamp;++frames;frame_ticks+=CPU::QPC()-begin;
        }
    }
    if (!valid) Msg("R1_ORIGINAL_VIEWER_FAILED reason=%s graphics=%08x",scene.error()?scene.error():"frame_or_configuration",graphics.error());
    Msg("R1_ORIGINAL_VIEWER_SUMMARY mode=%s frames=%u captures=%u segments=%u sector_mask=%08x connected=%u input_frames=%u back_exit=%u move=%u look=%u reset=%u away=%u frame_ticks=%I64u render_ticks=%I64u present_ticks=%I64u capture_ticks=%I64u qpc_freq=%I64u gpu_time=unavailable",
        interactive?"interactive":"automatic",frames,captures,segments_done,sector_mask,connected,input_frames,back_exit?1:0,moved?1:0,looked?1:0,reset?1:0,away?1:0,
        frame_ticks,render_ticks,present_ticks,capture_ticks,CPU::qpc_freq);
    valid=scene.shutdown() && valid;valid=graphics.shutdown() && valid;
    original_memory("viewer_released");
    Msg("R1_ORIGINAL_VIEWER %s glow_draw=%s",valid?"PASS":"FAIL",glows?"original_CGlowManager":"NOT_TESTED");
    return valid;
}
