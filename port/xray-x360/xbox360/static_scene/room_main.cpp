#include "../../xr_3da/stdafx.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/static_camera_input.h"

namespace {
    HANDLE trace_file=INVALID_HANDLE_VALUE;
    bool trace_failed=false;
    const unsigned width=640,height=360;
    void trace(const char* format, ...) {
        char line[1536]; va_list args;
        va_start(args,format); _vsnprintf(line,sizeof(line)-3,format,args); va_end(args);
        line[sizeof(line)-3]=0; strcat_s(line,"\r\n");
        OutputDebugStringA(line);
        DWORD written=0, length=static_cast<DWORD>(strlen(line));
        if (trace_file==INVALID_HANDLE_VALUE || !WriteFile(trace_file,line,length,&written,NULL) ||
            written!=length || !FlushFileBuffers(trace_file)) trace_failed=true;
    }
    void core_log(LPCSTR text) { trace("CORE %s",text); }
    void memory_sample(const char* stage) {
        MEMORYSTATUS status; ZeroMemory(&status,sizeof(status)); status.dwLength=sizeof(status);
        GlobalMemoryStatus(&status);
        trace("MEMORY stage=%s total_phys=%u avail_phys=%u xr_alloc_calls=%u source=guest_api",
            stage,status.dwTotalPhys,status.dwAvailPhys,Memory.stat_calls);
    }
    void le32(u8* bytes,u32 value) {
        for (unsigned i=0;i!=4;++i) bytes[i]=u8(value>>(i*8));
    }
    bool save_capture(xrRuntimeGraphics& graphics,const char* name) {
        DWORD* pixels=xr_alloc<DWORD>(width*height);
        if (!pixels) return false;
        if (!graphics.capture(pixels,width*height)) { xr_free(pixels); return false; }
        char path[128]; sprintf_s(path,sizeof(path),"game:\\captures\\%s.bmp",name);
        HANDLE file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        bool saved=file!=INVALID_HANDLE_VALUE;
        u8 header[54]; ZeroMemory(header,sizeof(header));
        header[0]='B';header[1]='M';le32(header+2,54+width*height*4);le32(header+10,54);
        le32(header+14,40);le32(header+18,width);le32(header+22,0u-height);
        header[26]=1;header[28]=32;le32(header+34,width*height*4);
        DWORD written=0;
        if (saved) saved=WriteFile(file,header,sizeof(header),&written,NULL) && written==sizeof(header);
        u8 row[width*4];
        for (unsigned y=0;y<height && saved;++y) {
            for (unsigned x=0;x<width;++x) le32(row+x*4,pixels[y*width+x]);
            saved=WriteFile(file,row,sizeof(row),&written,NULL) && written==sizeof(row);
        }
        if (file!=INVALID_HANDLE_VALUE) {
            if (!FlushFileBuffers(file)) saved=false;
            if (!CloseHandle(file)) saved=false;
        }
        trace("CAPTURE name=%s center=%08X saved=%u",name,pixels[(height/2)*width+width/2],saved?1u:0u);
        xr_free(pixels);
        return saved;
    }
    bool interactive_case() {
        char text[32]={0};
        HANDLE file=CreateFileA("game:\\scene_case.txt",GENERIC_READ,FILE_SHARE_READ,NULL,
            OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
        if (file==INVALID_HANDLE_VALUE) return false;
        DWORD read=0; ReadFile(file,text,sizeof(text)-1,&read,NULL);CloseHandle(file);
        return !strcmp(text,"interactive");
    }
    void camera(unsigned frame,bool interactive,Fvector& eye,Fvector& target) {
        static const float eyes[3][3]={{0,1.7f,-4},{2,2.1f,-3},{-2,2.3f,0}};
        static const float targets[3][3]={{0,1.4f,3},{0,1.2f,2},{0,1.2f,3}};
        const unsigned pose=interactive?0:(frame/60)%3, next=(pose+1)%3;
        const float part=interactive?0:float(frame%60)/60;
        eye.set(eyes[pose][0],eyes[pose][1],eyes[pose][2]);
        target.set(targets[pose][0],targets[pose][1],targets[pose][2]);
        Fvector other;other.set(eyes[next][0],eyes[next][1],eyes[next][2]);eye.lerp(eye,other,part);
        other.set(targets[next][0],targets[next][1],targets[next][2]);target.lerp(target,other,part);
    }
}

int __cdecl main()
{
    trace_file=CreateFileA("game:\\scene_trace.txt",GENERIC_WRITE,FILE_SHARE_READ,NULL,
        CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (trace_file==INVALID_HANDLE_VALUE) return 20;
    const bool interactive=interactive_case();
    trace("BOOT mode=%s",interactive?"interactive":"automatic");
    Core._initialize("xray_scene",core_log,TRUE,"game:\\runtime_fs.ltx");
    memory_sample("core_ready");
    xrRuntimeGraphics graphics;
    xrR1StaticScene scene;
    int code=0;
    unsigned frames=0,captures=0,connected=0,input_frames=0;
    bool moved=false,looked=false,reset=false,back_exit=false;
    Fvector offset;offset.set(0,0,0);
    float yaw=0,pitch=0;
    u64 frame_ticks=0;
    if (xr_r1_camera_axis(-32768,7849)!=-1 || xr_r1_camera_axis(32767,7849)!=1 ||
        xr_r1_camera_axis(7849,7849)!=0 || xr_r1_camera_axis(20308,7849)!=.5f) code=1;
    else trace("CAMERA_AXIS_TEST PASS");
    if (!code && !graphics.initialize(width,height,true)) code=2;
    if (!code && !scene.initialize(graphics.device_handle(),width,height)) code=3;
    if (!code && !scene.load()) { trace("LOAD_FAILED stage=%s",scene.error());code=4; }
    if (!code) {
        memory_sample("scene_loaded");
        Fmatrix projection; projection.build_projection(PI/3,float(height)/width,.2f,50.f);
        const unsigned limit=interactive?3600:180;
        for (unsigned frame=0;frame<limit;++frame) {
            const u64 begin=CPU::QPC();
            Fvector eye,target,up;camera(frame,interactive,eye,target);up.set(0,1,0);
            const char* input_capture=NULL;
            XINPUT_STATE input;ZeroMemory(&input,sizeof(input));
            const DWORD input_result=XInputGetState(0,&input);
            if (input_result==ERROR_SUCCESS) {
                ++connected;
                if (interactive) {
                const float lx=xr_r1_camera_axis(input.Gamepad.sThumbLX,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
                const float ly=xr_r1_camera_axis(input.Gamepad.sThumbLY,XINPUT_GAMEPAD_LEFT_THUMB_DEADZONE);
                const float rx=xr_r1_camera_axis(input.Gamepad.sThumbRX,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
                const float ry=xr_r1_camera_axis(input.Gamepad.sThumbRY,XINPUT_GAMEPAD_RIGHT_THUMB_DEADZONE);
                yaw+=rx*.025f;pitch+=ry*.02f;clamp(pitch,-.8f,.8f);
                Fvector forward;forward.sub(target,eye);forward.y=0;forward.normalize_safe();
                const xr_r1_camera_ground_basis basis=xr_r1_camera_ground_axes(forward.x,forward.z,_sin(yaw),_cos(yaw));
                forward.set(basis.forward_x,0,basis.forward_z);
                Fvector right;right.set(basis.right_x,0,basis.right_z);
                offset.mad(forward,ly*.05f);offset.mad(right,lx*.05f);
                if ((lx || ly) && !moved) { moved=true;input_capture="input_move"; }
                if ((rx || ry) && !looked) { looked=true;input_capture="input_look"; }
                if (input.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_UP) offset.y+=.05f;
                if (input.Gamepad.wButtons&XINPUT_GAMEPAD_DPAD_DOWN) offset.y-=.05f;
                if (lx || ly || rx || ry || input.Gamepad.wButtons) ++input_frames;
                if (input.Gamepad.wButtons&XINPUT_GAMEPAD_B) {
                    offset.set(0,0,0);yaw=pitch=0;
                    if (!reset) { reset=true;input_capture="input_reset"; }
                }
                if (input.Gamepad.wButtons&XINPUT_GAMEPAD_BACK) { back_exit=true;break; }
                }
            }
            Fvector direction;direction.sub(target,eye);direction.normalize_safe();
            const float x=direction.x*_cos(yaw)+direction.z*_sin(yaw);
            direction.z=direction.z*_cos(yaw)-direction.x*_sin(yaw);direction.x=x;
            direction.y+=pitch;direction.normalize_safe();eye.add(offset);target.add(eye,direction);
            Fmatrix view;view.build_camera(eye,target,up);
            if (!graphics.clear(0xFF0C101D) || !scene.render(view,projection,true)) {
                trace("FRAME_FAILED index=%u hresult=%08X",frame,graphics.error());code=5;break;
            }
            if (input_capture) {
                trace("CAMERA_INPUT name=%s frame=%u eye=%.6f,%.6f,%.6f target=%.6f,%.6f,%.6f yaw=%.6f pitch=%.6f packet=%u",
                    input_capture,frame,eye.x,eye.y,eye.z,target.x,target.y,target.z,yaw,pitch,input.dwPacketNumber);
                if (!save_capture(graphics,input_capture)) { code=6;break; }
                ++captures;
            }
            if (frame==0 || frame==60 || frame==120) {
                char name[16];sprintf_s(name,sizeof(name),"pose%u",frame/60);
                if (!save_capture(graphics,name)) { code=6;break; }
                ++captures;
                trace("CAMERA frame=%u eye=%.3f,%.3f,%.3f input_result=%u",frame,eye.x,eye.y,eye.z,input_result);
                memory_sample(name);
            }
            if (!graphics.present()) { code=7;break; }
            ++frames; frame_ticks+=CPU::QPC()-begin;
        }
        if (!code && !interactive) {
            Fvector eye,target,up;camera(0,false,eye,target);up.set(0,1,0);
            Fmatrix view;view.build_camera(eye,target,up);
            if (!graphics.clear(0xFF0C101D) || !scene.render(view,projection,false) ||
                !save_capture(graphics,"depth_off") || !graphics.present()) code=8;
            else ++captures;
        }
        if (!code && !interactive) {
            Fvector eye,target,up;eye.set(0,1.7f,-4);target.set(0,1.7f,-5);up.set(0,1,0);
            Fmatrix view;view.build_camera(eye,target,up);
            DWORD pixel=0;
            const bool away=graphics.clear(0xFF0C101D) && scene.render(view,projection,true) &&
                RCache.stat.calls==0 && graphics.present(&pixel) && pixel==0xFF0C101D;
            trace("CAMERA_AWAY_CHECK %s pixel=%08X calls=%u",away?"PASS":"FAIL",pixel,RCache.stat.calls);
            if (!away) code=14;
        }
    }
    trace("FRAME_SUMMARY frames=%u captures=%u connected=%u input_frames=%u cpu_ticks=%I64u qpc_freq=%I64u gpu_time=unavailable",
        frames,captures,connected,input_frames,frame_ticks,CPU::qpc_freq);
    if (interactive) trace("INPUT_SUMMARY move=%u look=%u reset=%u back_exit=%u",moved?1:0,looked?1:0,reset?1:0,back_exit?1:0);
    if (!scene.shutdown() && !code) code=9;
    memory_sample("scene_stopped");
    if (!graphics.shutdown() && !code) code=10;
    memory_sample("graphics_stopped");
    Core._destroy();
    const bool cleared=!mem_initialized && !xr_FS && !xr_EFS && !LogFile &&
        !g_pStringContainer && !g_pSharedMemoryContainer;
    if (!cleared && !code) code=11;
    if (trace_failed && !code) code=12;
    trace("R1_STATIC_SCENE %s code=%d frames=%u captures=%u core_clear=%u",
        code?"FAIL":"PASS",code,frames,captures,cleared?1u:0u);
    if (trace_failed && !code) code=12;
    if (!CloseHandle(trace_file) && !code) code=13;
    trace_file=INVALID_HANDLE_VALUE;
    return code;
}
