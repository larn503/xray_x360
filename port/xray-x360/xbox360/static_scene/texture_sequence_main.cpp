#include "../../xr_3da/stdafx.h"
#include "../../xr_3da/ResourceManager.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/r1_ff_geometry_xbox.h"
#include "../../xr_3da/texture_sequence_xbox.h"
#include <stdarg.h>
extern "C" void xr_private_memory_snapshot(u64*,u64*,u32*,bool);
namespace {
const unsigned width=640,height=360;
char trace[65536];unsigned used=0,checks=0,failures=0,captures=0;bool overflow=false;
void record(const char* format,...)
{
    if(overflow)return;va_list args;va_start(args,format);
    const int n=_vsnprintf(trace+used,sizeof(trace)-used,format,args);va_end(args);
    if(n<0 || unsigned(n)>=sizeof(trace)-used){overflow=true;return;}used+=unsigned(n);
}
void check(bool value,const char* name){++checks;if(!value)++failures;record("CHECK %s index=%u name=%s\n",value?"PASS":"FAIL",checks,name);}
void core_log(LPCSTR line){record("CORE %s\n",line);}
void memory(const char* stage,unsigned cycle)
{
    MEMORYSTATUS s;ZeroMemory(&s,sizeof(s));s.dwLength=sizeof(s);GlobalMemoryStatus(&s);
    record("MEMORY stage=%s cycle=%u total=%u available=%u calls=%u\n",stage,cycle,s.dwTotalPhys,s.dwAvailPhys,Memory.stat_calls);
}
void le32(u8* p,u32 v){for(unsigned i=0;i<4;++i)p[i]=u8(v>>(8*i));}
bool capture(xrRuntimeGraphics& graphics,unsigned cycle,const char* name,unsigned ordinal,unsigned clock)
{
    DWORD* pixels=xr_alloc<DWORD>(width*height);const bool captured=graphics.capture(pixels,width*height);
    char path[256];sprintf_s(path,sizeof(path),"game:\\captures\\c%u_%s_%02u.bmp",cycle,name,ordinal);
    FILE* f=captured?fopen(path,"wb"):NULL;bool ok=f!=NULL;
    u8 header[54];ZeroMemory(header,sizeof(header));header[0]='B';header[1]='M';le32(header+2,54+width*height*4);le32(header+10,54);
    le32(header+14,40);le32(header+18,width);le32(header+22,0u-height);header[26]=1;header[28]=32;le32(header+34,width*height*4);
    if(ok)ok=fwrite(header,1,sizeof(header),f)==sizeof(header);
    u8 row[width*4];for(unsigned y=0;y<height && ok;++y){for(unsigned x=0;x<width;++x)le32(row+4*x,pixels[y*width+x]);ok=fwrite(row,1,sizeof(row),f)==sizeof(row);}
    if(f && fclose(f))ok=false;
    record("CAPTURE cycle=%u name=%s ordinal=%u clock=%u center=%08x saved=%u\n",cycle,name,ordinal,clock,captured?pixels[(height/2)*width+width/2]:0,unsigned(ok));
    xr_free(pixels);if(ok)++captures;return ok;
}
bool draw(xrRuntimeGraphics& graphics,ref_shader& shader,ref_geom& geometry,unsigned cycle,const char* name,unsigned ordinal,unsigned clock)
{
    Device.dwTimeContinual=clock;
    if(!graphics.clear(0xFF000000))return false;
    RCache.OnFrameBegin();
    RCache.set_Shader(shader);RCache.set_xform_world(Fidentity);RCache.set_xform_view(Fidentity);RCache.set_xform_project(Fidentity);RCache.set_CullMode(CULL_NONE);
    u32 offset=0;FVF::LIT* vertices=static_cast<FVF::LIT*>(RCache.Vertex.Lock(4,geometry->vb_stride,offset));
    vertices[0].set(-.8f,.8f,.5f,0xFFFFFFFF,0,0);vertices[1].set(.8f,.8f,.5f,0xFFFFFFFF,1,0);
    vertices[2].set(-.8f,-.8f,.5f,0xFFFFFFFF,0,1);vertices[3].set(.8f,-.8f,.5f,0xFFFFFFFF,1,1);
    RCache.Vertex.Unlock(4,geometry->vb_stride);RCache.set_Geometry(geometry);RCache.Render(D3DPT_TRIANGLELIST,offset,0,4,0,2);
    const bool drew=RCache.stat.calls==1;
    RCache.OnFrameEnd();++Device.dwFrame;
    return drew && capture(graphics,cycle,name,ordinal,clock) && graphics.present();
}
bool state(ref_texture& texture,unsigned count,bool cycle)
{
    return texture->flags.bLoaded && !texture->flags.bUser && texture->seqDATA.size()==count &&
        texture->seqMSPF==(count?40u:0u) && !!texture->flags.seqCycles==cycle && texture->flags.MemoryUsage==(count?576u:192u);
}
bool reset(ref_texture& texture)
{
    texture->Unload();return !texture->flags.bLoaded && !texture->pSurface && texture->seqDATA.empty() && !texture->seqMSPF && !texture->flags.seqCycles && !texture->flags.MemoryUsage;
}
void failed_transaction(IDirect3DDevice9* device,const char* name,const char* expected,bool null_device=false,bool occupied=false)
{
    u64 before=0,after=0,high=0;u32 errors=0;xr_private_memory_snapshot(&before,&high,&errors,false);
    bool intact=false;const char* reason="unset";
    {
        xr_texture_sequence::resources output;
        IDirect3DBaseTexture9* initial=NULL;
        if(occupied){u32 bytes=0;initial=xr_r1_load_named_dds_xbox(device,"red",bytes);if(initial)output.frames.push_back(initial);}
        string_path file;FS.update_path(file,"$game_textures$",name);
        const bool loaded=xr_texture_sequence::load(null_device?NULL:device,file,output,reason);
        intact=!loaded && !strcmp(reason,expected) && !output.ms && !output.source_bytes && !output.cycled &&
            (occupied?(initial && output.frames.size()==1 && output.frames[0]==initial):output.frames.empty());
    }
    xr_private_memory_snapshot(&after,&high,&errors,false);
    record("ROLLBACK name=%s reason=%s intact=%u before=%I64u after=%I64u errors=%u\n",name,reason,unsigned(intact),before,after,errors);
    check(intact && before==after && !errors,name);
}
}
int main()
{
    for(unsigned cycle=0;cycle<2;++cycle){
        u64 before=0,after=0,high=0;u32 errors=0;xr_private_memory_snapshot(&before,&high,&errors,false);
        Core._initialize("texture_sequence_gpu",core_log,TRUE,"game:\\runtime_fs.ltx");
        check(xr_FS && xr_EFS && LogFile,"Core_ready");
        {
            xrRuntimeGraphics graphics;xrR1StaticScene scene;
            const bool graphics_ready=graphics.initialize(width,height,true);check(graphics_ready,"graphics_ready");
            const bool ready=graphics_ready && scene.initialize(graphics.device_handle(),width,height);check(ready,"actual_resources_ready");
            if(ready){
                {
                    ref_shader normal,cycled,plain;normal.create("native_static","normal");cycled.create("native_static","cycled");plain.create("native_static","plain");
                    ref_texture tn,tc,tp;tn.create("normal");tc.create("cycled");tp.create("plain");
                    check(state(tn,3,false) && state(tc,3,true) && state(tp,0,false),"actual_loaded_metadata");
                    ref_geom geometry;const bool geom=xr_r1_create_ff_geometry_xbox(geometry,xr_r1_ff_lit,RCache.Vertex.Buffer(),RCache.QuadIB);check(geom,"actual_dynamic_geometry");
                    memory("loaded",cycle);
                    failed_transaction(graphics.device_handle(),"malformed.seq","rate_range");
                    failed_transaction(graphics.device_handle(),"missing_frame.seq","sequence_frame_load");
                    failed_transaction(graphics.device_handle(),"invalid_frame.seq","sequence_frame_load");
                    failed_transaction(graphics.device_handle(),"normal.seq","sequence_request",true);
                    failed_transaction(graphics.device_handle(),"cycled.seq","sequence_request",false,true);
                    if(geom){
                        const unsigned clocks[8]={0,39,40,79,80,119,120,0xFFFFFFFFu};
                        const unsigned reverse[8]={0,40,80,120,160,200,240,0xFFFFFFFFu};
                        for(unsigned i=0;i<8;++i)check(draw(graphics,normal,geometry,cycle,"normal",i,clocks[i]),"normal_frame");
                        for(unsigned i=0;i<8;++i)check(draw(graphics,cycled,geometry,cycle,"cycled",i,reverse[i]),"cycled_frame");
                        check(draw(graphics,plain,geometry,cycle,"plain",0,0),"plain_frame");
                    }
                    graphics.device_handle()->BlockUntilIdle();RCache.OnFrameEnd();
                    const bool unloaded=reset(tn) && reset(tc) && reset(tp);check(unloaded,"actual_unloaded_state");
                    tn->Load();tc->Load();tp->Load();check(state(tn,3,false) && state(tc,3,true) && state(tp,0,false),"actual_reloaded_state");
                    if(geom){
                        check(draw(graphics,normal,geometry,cycle,"reload_normal",0,40),"reloaded_normal_frame");
                        check(draw(graphics,cycled,geometry,cycle,"reload_cycled",0,160),"reloaded_cycled_frame");
                        check(draw(graphics,plain,geometry,cycle,"reload_plain",0,0),"reloaded_plain_frame");
                    }
                    geometry.destroy();normal.destroy();cycled.destroy();plain.destroy();tn.destroy();tc.destroy();tp.destroy();
                }
            }
            check(scene.shutdown(),"actual_resources_cleanup");check(graphics.shutdown(),"actual_graphics_cleanup");
        }
        memory("before_Core_cleanup",cycle);Core._destroy();
        xr_private_memory_snapshot(&after,&high,&errors,false);
        record("PRIVATE cycle=%u before=%I64u after=%I64u high=%I64u errors=%u\n",cycle,before,after,high,errors);
        check(!xr_FS && !xr_EFS && !LogFile && !g_pStringContainer && !g_pSharedMemoryContainer && !Device.Resources && !HW.pDevice && before==after && !errors,"actual_Core_cleanup");
    }
    const int code=failures || overflow || captures!=40?3:0;
    record("TEXTURE_SEQUENCE_GPU_RESULT checks=%u failures=%u cycles=2 captures=%u overflow=%u main_return=%d\n",checks,failures,captures,unsigned(overflow),code);
    FILE* f=fopen("game:\\texture_sequence_gpu.txt","wb");if(!f)return 4;
    const bool saved=fwrite(trace,1,used,f)==used;if(fclose(f) || !saved)return 5;return code;
}
