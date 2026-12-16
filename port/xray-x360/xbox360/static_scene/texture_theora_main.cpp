#include "../../xr_3da/stdafx.h"
#include "../../xr_3da/ResourceManager.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/r1_ff_geometry_xbox.h"
#include "../../xr_3da/xrRender_R1/r1_screen_xbox.h"
#include "../../xr_3da/renderer_lua_vm_xbox.h"
#include "../../xr_3da/ai_script_lua_extension.h"
#include "../../xr_3da/engine_doug_lea_xbox.h"
#include "../../xr_3da/texture_theora_xbox.h"
#include <stdarg.h>
extern "C" void xr_private_memory_snapshot(u64*,u64*,u32*,bool);
namespace {
const unsigned width=1280,height=720;
char trace[65536];unsigned used=0,checks=0,failures=0,captures=0;bool overflow=false;
struct movie {char name[256];unsigned index,w,h,n,d,duration;} movies[3];
void record(const char* format,...){if(overflow)return;va_list a;va_start(a,format);const int n=_vsnprintf(trace+used,sizeof(trace)-used,format,a);va_end(a);if(n<0||unsigned(n)>=sizeof(trace)-used){overflow=true;return;}used+=unsigned(n);}
void check(bool ok,const char* name){++checks;if(!ok)++failures;record("CHECK %s index=%u name=%s\n",ok?"PASS":"FAIL",checks,name);}
void core_log(LPCSTR text){record("CORE %s\n",text);}
unsigned time(const movie& m,unsigned frame){return unsigned((u64(frame)*m.d*1000+m.n-1)/m.n);}
void le32(u8* p,u32 v){for(unsigned i=0;i<4;++i)p[i]=u8(v>>(8*i));}
void memory(const char* stage,unsigned cycle){MEMORYSTATUS s;ZeroMemory(&s,sizeof(s));s.dwLength=sizeof(s);GlobalMemoryStatus(&s);record("MEMORY stage=%s cycle=%u total=%u available=%u core_calls=%u lua_used=%u\n",stage,cycle,s.dwTotalPhys,s.dwAvailPhys,Memory.stat_calls,u32(xr_engine_dlmalloc_used_bytes()));}
bool capture(xrRuntimeGraphics& graphics,unsigned cycle,unsigned which,unsigned phase){
    DWORD* pixels=xr_alloc<DWORD>(width*height);bool ok=graphics.capture(pixels,width*height);char name[180];sprintf_s(name,sizeof(name),"game:\\captures\\c%u_m%u_p%02u.bmp",cycle,which,phase);FILE* f=ok?fopen(name,"wb"):NULL;if(!f)ok=false;
    u8 header[54];ZeroMemory(header,sizeof(header));header[0]='B';header[1]='M';le32(header+2,54+width*height*4);le32(header+10,54);le32(header+14,40);le32(header+18,width);le32(header+22,0u-height);header[26]=1;header[28]=32;le32(header+34,width*height*4);
    if(ok)ok=fwrite(header,1,54,f)==54;u8 row[width*4];for(unsigned y=0;y<height&&ok;++y){for(unsigned x=0;x<width;++x)le32(row+4*x,pixels[y*width+x]);ok=fwrite(row,1,sizeof(row),f)==sizeof(row);}if(f&&fclose(f))ok=false;
    record("CAPTURE cycle=%u movie=%u phase=%u center=%08x saved=%u\n",cycle,which,phase,pixels[(32+movies[which].h/2)*width+32+movies[which].w/2],unsigned(ok));xr_free(pixels);if(ok)++captures;return ok;
}
bool draw(xrRuntimeGraphics& graphics,ref_shader& shader,ref_geom& geom,ref_texture& texture,unsigned cycle,unsigned which,unsigned phase,unsigned clock){
    Device.dwTimeContinual=clock;const movie& m=movies[which];const DWORD background=phase&1?0xff905020u:0xff234567u;
    if(!graphics.clear(background))return false;CHK_DX(HW.pDevice->Clear(0,NULL,D3DCLEAR_ZBUFFER,0,0.f,0));D3DVIEWPORT9 viewport={phase==13?16:0,phase==13?8:0,phase==13?1248:width,phase==13?704:height,0,1};CHK_DX(HW.pDevice->SetViewport(&viewport));RCache.OnFrameBegin();RCache.set_Shader(shader);RCache.set_CullMode(CULL_NONE);
    u32 offset=0;FVF::TL* vertices=static_cast<FVF::TL*>(RCache.Vertex.Lock(4,geom->vb_stride,offset));
    const float right=32.f+m.w,bottom=32.f+m.h,u=float(m.w)/texture->get_Width(),v=float(m.h)/texture->get_Height();
    vertices[0].set(31.5f,31.5f,.5f,1,0xffffffffu,0,0);vertices[1].set(right-.5f,31.5f,.5f,1,0xffffffffu,u,0);
    vertices[2].set(31.5f,bottom-.5f,.5f,1,0xffffffffu,0,v);vertices[3].set(right-.5f,bottom-.5f,.5f,1,0xffffffffu,u,v);
    RCache.Vertex.Unlock(4,geom->vb_stride);RCache.set_Geometry(geom);RCache.Render(D3DPT_TRIANGLELIST,offset,0,4,0,2);const bool drew=RCache.stat.calls==1;
    DWORD depth=1,blend=0,func=0,write=1;HW.pDevice->GetRenderState(D3DRS_ZENABLE,&depth);HW.pDevice->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend);HW.pDevice->GetRenderState(D3DRS_ZFUNC,&func);HW.pDevice->GetRenderState(D3DRS_ZWRITEENABLE,&write);
    record("FRAME cycle=%u movie=%u phase=%u clock=%u sync=%u playing=%u depth=%u blend=%u func=%u write=%u viewport=%u,%u,%u,%u loaded=%u bytes=%u\n",cycle,which,phase,clock,texture->m_play_time,unsigned(!!texture->video_IsPlaying()),depth,blend,func,write,viewport.X,viewport.Y,viewport.Width,viewport.Height,unsigned(texture->flags.bLoaded),texture->flags.MemoryUsage);
    RCache.OnFrameEnd();++Device.dwFrame;const bool saved=capture(graphics,cycle,which,phase);D3DVIEWPORT9 full={0,0,width,height,0,1};CHK_DX(HW.pDevice->SetViewport(&full));const bool presented=graphics.present();return drew && (!depth || func==D3DCMP_ALWAYS) && !write && !!blend && saved && presented;
}
void rollback(IDirect3DDevice9* device,const char* name,const char* wanted,bool null_device=false,bool occupied=false){
    u64 before=0,after=0,high=0;u32 errors=0;xr_private_memory_snapshot(&before,&high,&errors,false);const char* reason="unset";bool ok=false;
    {xr_texture_theora::resources output;string_path file;FS.update_path(file,"$game_textures$",name);CTheoraSurface* prior_video=NULL;IDirect3DTexture9* prior_texture=NULL;
        if(occupied){string_path valid;FS.update_path(valid,"$game_textures$",movies[0].name);xr_texture_theora::load(device,valid,0,output,reason);prior_video=output.video;prior_texture=output.texture;}
        const u32 prior_bytes=output.bytes;const bool loaded=xr_texture_theora::load(null_device?NULL:device,file,0,output,reason);
        ok=!loaded&&!strcmp(reason,wanted)&&output.video==prior_video&&output.texture==prior_texture&&output.bytes==prior_bytes&&(!occupied||(prior_video&&prior_texture));
    }
    xr_private_memory_snapshot(&after,&high,&errors,false);record("ROLLBACK name=%s reason=%s intact=%u before=%I64u after=%I64u errors=%u\n",name,reason,unsigned(ok),before,after,errors);check(ok&&before==after&&!errors,"movie_rollback");
}
bool unloaded(ref_texture& t){t->Unload();return !t->flags.bLoaded&&!t->flags.MemoryUsage&&!t->pTheora&&!t->pSurface&&!t->desc_cache&&!t->seqMSPF&&t->seqDATA.empty()&&!t->video_IsPlaying();}
void run_movie(xrRuntimeGraphics& graphics,ref_geom& geom,unsigned cycle,unsigned which){
    movie& m=movies[which];Device.dwTimeContinual=0;ref_texture texture;char base[256];strcpy_s(base,sizeof(base),m.name);*strrchr(base,'.')=0;texture.create(base);
    check(texture->flags.bLoaded&&texture->pTheora&&texture->pSurface&&texture->video_IsPlaying()&&texture->get_Width()>=m.w&&texture->get_Height()>=m.h,"movie_loaded");
    ref_shader shader=Device.Resources->_lua_Create("hud\\movie",base);
    const bool actual=shader&&shader->E[0]&&shader->E[0]->passes.size()==1&&shader->E[0]->passes[0]->ps->cName=="yuv2rgb"&&shader->E[0]->passes[0]->vs->cName==xr_r1_rhw_screen_vertex_name_xbox();
    record("MATERIAL cycle=%u movie=%u actual=%u name=hud_movie ps=yuv2rgb\n",cycle,which,unsigned(actual));check(actual,"original_lua_material");
    const unsigned t1=time(m,1),t2=time(m,2);
    check(draw(graphics,shader,geom,texture,cycle,which,0,0),"initial_frame");
    check(draw(graphics,shader,geom,texture,cycle,which,1,0),"repeated_frame");
    check(draw(graphics,shader,geom,texture,cycle,which,2,t1),"clock_frame1");
    texture->video_Play(FALSE,1000);check(draw(graphics,shader,geom,texture,cycle,which,3,50000),"external_start");
    texture->video_Sync(1000+t1);check(draw(graphics,shader,geom,texture,cycle,which,4,50001),"external_frame1");
    texture->video_Pause(TRUE);texture->video_Sync(900000);check(!texture->video_IsPlaying()&&draw(graphics,shader,geom,texture,cycle,which,5,50002),"paused_frame");
    texture->video_Pause(FALSE);texture->video_Sync(900100);check(texture->video_IsPlaying()&&draw(graphics,shader,geom,texture,cycle,which,6,50003),"resume_reanchor");
    texture->video_Sync(900100+t2-t1);check(draw(graphics,shader,geom,texture,cycle,which,7,50004),"resume_frame2");
    texture->video_Stop();check(!texture->video_IsPlaying()&&draw(graphics,shader,geom,texture,cycle,which,8,50005),"stopped_retained_image");
    Device.dwTimeContinual=5000;texture->video_Play(TRUE);check(texture->m_play_time==0xffffffffu&&draw(graphics,shader,geom,texture,cycle,which,9,5000),"default_clock_recovery");
    check(draw(graphics,shader,geom,texture,cycle,which,10,5000+3*m.duration+t2),"multi_period_loop");
    check(unloaded(texture),"actual_movie_unload");Device.dwTimeContinual=0;texture->Load();check(texture->flags.bLoaded&&texture->pTheora&&texture->video_IsPlaying(),"actual_movie_reload");
    check(draw(graphics,shader,geom,texture,cycle,which,11,0),"reloaded_frame0");Device.dwTimeContinual=0xfffffff0u;texture->video_Play(TRUE);check(draw(graphics,shader,geom,texture,cycle,which,12,40),"clock_wrap_frame1");
    Device.dwTimeContinual=7000;texture->video_Play(FALSE);check(draw(graphics,shader,geom,texture,cycle,which,13,7000),"shifted_viewport_frame0");
    shader.destroy();texture.destroy();
}
}
int main(){
    FILE* input=fopen("game:\\movie_cases.txt","rb");if(!input)return 2;for(unsigned i=0;i<3;++i){movie& m=movies[i];if(fscanf(input,"%255s %u %u %u %u %u %u",m.name,&m.index,&m.w,&m.h,&m.n,&m.d,&m.duration)!=7){fclose(input);return 2;}}fclose(input);
    for(unsigned cycle=0;cycle<2;++cycle){
        u64 before=0,after=0,high=0;u32 errors=0;xr_private_memory_snapshot(&before,&high,&errors,false);Core._initialize("texture_theora_gpu",core_log,TRUE,"game:\\runtime_fs.ltx");check(xr_FS&&xr_EFS&&LogFile,"Core_ready");
        {xrRuntimeGraphics graphics;xrR1StaticScene scene;const bool ready=graphics.initialize(width,height,true);check(ready,"graphics_ready");const bool resources=ready&&scene.initialize(graphics.device_handle(),width,height,false);check(resources,"real_resources_ready");
            if(resources){const size_t lua_before=xr_engine_dlmalloc_used_bytes();xr_r1_renderer_lua_initialize_xbox(Device.Resources->LSVM);check(Device.Resources->LSVM!=NULL,"actual_renderer_vm");
                string_path script;FS.update_path(script,"$game_shaders$","r1\\hud_movie.s");check(Script::bfLoadFileIntoNamespace(Device.Resources->LSVM,script,"hud_movie",true)&&Device.Resources->_lua_HasShader("hud\\movie"),"original_material_script");
                {ref_geom geom;const bool geometry=xr_r1_create_ff_geometry_xbox(geom,xr_r1_ff_tl,RCache.Vertex.Buffer(),RCache.QuadIB);check(geometry,"actual_TL_geometry");
                    rollback(graphics.device_handle(),"negative\\crc.ogm","page_crc_or_sync");rollback(graphics.device_handle(),"negative\\mismatch.ogm","alpha_metadata_mismatch");rollback(graphics.device_handle(),movies[0].name,"movie_request",true);rollback(graphics.device_handle(),movies[0].name,"movie_request",false,true);
                    {
                        u64 before=0,after=0,high=0;u32 errors=0;xr_private_memory_snapshot(&before,&high,&errors,false);bool good=false;const char* rejected="unset";
                        {xr_texture_theora::resources pending;string_path name;FS.update_path(name,"$game_textures$",movies[0].name);const char* reason="unset";bool changed=true;
                            good=xr_texture_theora::load(graphics.device_handle(),name,1000,pending,reason);
                            good=good&&!xr_texture_theora::update(*pending.video,pending.texture,999,changed,reason)&&!changed&&pending.video->Valid();rejected=reason;
                            good=good&&!strcmp(reason,"clock_before_start")&&xr_texture_theora::update(*pending.video,pending.texture,1000,changed,reason)&&changed;
                        }
                        xr_private_memory_snapshot(&after,&high,&errors,false);record("CLOCK_ROLLBACK reason=%s recovered=%u before=%I64u after=%I64u errors=%u\n",rejected,unsigned(good),before,after,errors);check(good&&before==after&&!errors,"invalid_clock_recovery");
                    }
                    memory("loaded",cycle);if(geometry)for(unsigned i=0;i<3;++i)run_movie(graphics,geom,cycle,i);geom.destroy();}
                RCache.OnFrameEnd();xr_r1_renderer_lua_destroy_xbox(Device.Resources->LSVM);check(!Device.Resources->LSVM&&xr_engine_dlmalloc_used_bytes()==lua_before,"actual_renderer_vm_cleanup");}
            check(scene.shutdown(),"actual_resources_cleanup");check(graphics.shutdown(),"actual_graphics_cleanup");}
        memory("before_Core_cleanup",cycle);Core._destroy();xr_private_memory_snapshot(&after,&high,&errors,false);record("PRIVATE cycle=%u before=%I64u after=%I64u high=%I64u errors=%u codec_libc_excluded=1\n",cycle,before,after,high,errors);
        check(!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer&&!Device.Resources&&!HW.pDevice&&before==after&&!errors,"actual_Core_cleanup");
    }
    const int code=failures||overflow||checks!=138||captures!=84?3:0;record("TEXTURE_THEORA_GPU_RESULT checks=%u failures=%u cycles=2 captures=%u overflow=%u main_return=%d\n",checks,failures,captures,unsigned(overflow),code);
    FILE* output=fopen("game:\\texture_theora_gpu.txt","wb");if(!output)return 4;bool ok=fwrite(trace,1,used,output)==used;if(fclose(output)||!ok)return 5;return code;
}
