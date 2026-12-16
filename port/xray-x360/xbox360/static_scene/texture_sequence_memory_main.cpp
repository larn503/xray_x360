#include "../../xr_3da/stdafx.h"
#include "../../xr_3da/ResourceManager.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
#include <stdarg.h>
extern "C" void xr_private_memory_snapshot(u64*,u64*,u32*,bool);
namespace {
char trace[65536];unsigned used=0,checks=0,failures=0;bool overflow=false;
void record(const char* format,...){if(overflow)return;va_list a;va_start(a,format);const int n=_vsnprintf(trace+used,sizeof(trace)-used,format,a);va_end(a);if(n<0 || unsigned(n)>=sizeof(trace)-used){overflow=true;return;}used+=unsigned(n);}
void check(bool ok,const char* name){++checks;if(!ok)++failures;record("CHECK %s index=%u name=%s\n",ok?"PASS":"FAIL",checks,name);}
void core_log(LPCSTR line){record("CORE %s\n",line);}
u64 sample(unsigned cycle,const char* stage){u64 live=0,high=0;u32 errors=0;xr_private_memory_snapshot(&live,&high,&errors,false);record("SAMPLE cycle=%u stage=%s live=%I64u high=%I64u errors=%u\n",cycle,stage,live,high,errors);return live;}
}
int main()
{
    for(unsigned cycle=0;cycle<6;++cycle){
        const unsigned mode=cycle%3;record("CASE cycle=%u mode=%u\n",cycle,mode);const u64 before=sample(cycle,"before_Core");
        Core._initialize("texture_memory",core_log,TRUE,"game:\\runtime_fs.ltx");check(xr_FS && LogFile,"Core_ready");sample(cycle,"Core_ready");
        {
            xrRuntimeGraphics graphics;xrR1StaticScene scene;
            const bool gpu=graphics.initialize(640,360,true);check(gpu,"graphics_ready");sample(cycle,"graphics_ready");
            const bool ready=gpu && scene.initialize(graphics.device_handle(),640,360);check(ready,"resources_ready");sample(cycle,"resources_ready");
            if(ready){
                {
                    ref_shader a,b,c;ref_texture ta,tb,tc;
                    if(mode){
                        const char* na=mode==1?"red":"normal";const char* nb=mode==1?"green":"cycled";const char* nc=mode==1?"blue":"plain";
                        a.create("native_static",na);b.create("native_static",nb);c.create("native_static",nc);ta.create(na);tb.create(nb);tc.create(nc);
                    }
                    sample(cycle,"textures_ready");
                    check(mode==0 || (ta->flags.bLoaded && tb->flags.bLoaded && tc->flags.bLoaded && ta->seqDATA.size()==(mode==2?3u:0u)),"actual_mode_metadata");
                }
                sample(cycle,"texture_refs_destroyed");
            }else check(false,"actual_mode_metadata");
            check(scene.shutdown(),"resources_cleanup");sample(cycle,"resources_cleanup");
            check(graphics.shutdown(),"graphics_cleanup");sample(cycle,"graphics_cleanup");
        }
        sample(cycle,"stack_owners_destroyed");Core._destroy();const u64 after=sample(cycle,"Core_cleanup");
        check(!xr_FS && !xr_EFS && !LogFile && !g_pStringContainer && !g_pSharedMemoryContainer && !Device.Resources && !HW.pDevice,"Core_cleanup");
        check(before==after,"zero_allocation_delta");
    }
    const int code=failures || overflow || checks!=48?3:0;record("TEXTURE_MEMORY_RESULT checks=%u failures=%u cycles=6 overflow=%u main_return=%d\n",checks,failures,unsigned(overflow),code);
    FILE* f=fopen("game:\\texture_memory.txt","wb");if(!f)return 4;const bool saved=fwrite(trace,1,used,f)==used;if(fclose(f) || !saved)return 5;return code;
}
