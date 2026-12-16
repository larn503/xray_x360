// Private Windows runtime observer, built only by the owned diagnostic project.
#include "stdafx.h"
#if defined(_XBOX) || !defined(_WIN32)
#error This observer requires the real Windows engine/R1 runtime
#endif
#include "ResourceManager.h"
#include "IGame_Persistent.h"
#include "HW.h"
#include <stdio.h>

namespace {
class renderer_observer : public pureFrame {
public:
    FILE* output;
    DWORD started;
    u32 frames;
    u32 elements;
    bool valid,inspected,requested_quit;
    renderer_observer():output(NULL),started(0),frames(0),elements(0),valid(true),inspected(false),requested_quit(false) {}
    void quit(bool good) {
        valid=valid&&good;requested_quit=true;
        if(output){fprintf(output,"WINDOWS_LUA_QUIT frames=%u valid=%u\n",frames,valid?1u:0u);fflush(output);}
        PostQuitMessage(0);
    }
    void material(LPCSTR name,u32 count) {
        ref_shader first(Device.Resources->_lua_Create(name,"$user$ff_pass"));
        ref_shader second(Device.Resources->_lua_Create(name,"$user$ff_pass"));
        const bool cache=first&&first==second;valid=valid&&cache;
        for(u32 element=0;element<count;++element){
            ShaderElement* item=first?first->E[element]._get():NULL;
            SPass* pass=item&&item->passes.size()==1?item->passes[0]._get():NULL;
            bool good=pass&&pass->state&&pass->state->state&&pass->ps&&pass->vs&&pass->constants&&pass->T;
            if(good)good=SUCCEEDED(pass->state->state->Apply());
            DWORD fog=0,zfunc=0,zwrite=0,blend=0,src=0,dst=0,alpha=0,aref=0;
            if(good){
                good=SUCCEEDED(HW.pDevice->GetRenderState(D3DRS_FOGENABLE,&fog))&&
                    SUCCEEDED(HW.pDevice->GetRenderState(D3DRS_ZFUNC,&zfunc))&&
                    SUCCEEDED(HW.pDevice->GetRenderState(D3DRS_ZWRITEENABLE,&zwrite))&&
                    SUCCEEDED(HW.pDevice->GetRenderState(D3DRS_ALPHABLENDENABLE,&blend))&&
                    SUCCEEDED(HW.pDevice->GetRenderState(D3DRS_SRCBLEND,&src))&&
                    SUCCEEDED(HW.pDevice->GetRenderState(D3DRS_DESTBLEND,&dst))&&
                    SUCCEEDED(HW.pDevice->GetRenderState(D3DRS_ALPHATESTENABLE,&alpha))&&
                    SUCCEEDED(HW.pDevice->GetRenderState(D3DRS_ALPHAREF,&aref));
            }
            fprintf(output,"WINDOWS_LUA_CASE name=%s element=%u pass=%u cache=%u ps=%s vs=%s textures=%u constants=%u fog=%u zfunc=%u zwrite=%u blend=%u src=%u dst=%u alpha=%u aref=%u\n",name,element,good?1u:0u,cache?1u:0u,pass&&pass->ps?pass->ps->cName.c_str():"none",pass&&pass->vs?pass->vs->cName.c_str():"none",pass&&pass->T?u32(pass->T->size()):0,pass&&pass->constants?u32(pass->constants->table.size()):0,u32(fog),u32(zfunc),u32(zwrite),u32(blend),u32(src),u32(dst),u32(alpha),u32(aref));
            if(pass&&pass->T)for(u32 i=0;i<pass->T->size();++i){
                const std::pair<u32,ref_texture>& t=(*pass->T)[i];DWORD address=0,min=0,mip=0,mag=0,projected=0;
                good=SUCCEEDED(HW.pDevice->GetSamplerState(t.first,D3DSAMP_ADDRESSU,&address))&&
                    SUCCEEDED(HW.pDevice->GetSamplerState(t.first,D3DSAMP_MINFILTER,&min))&&
                    SUCCEEDED(HW.pDevice->GetSamplerState(t.first,D3DSAMP_MIPFILTER,&mip))&&
                    SUCCEEDED(HW.pDevice->GetSamplerState(t.first,D3DSAMP_MAGFILTER,&mag))&&
                    SUCCEEDED(HW.pDevice->GetTextureStageState(t.first,D3DTSS_TEXTURETRANSFORMFLAGS,&projected))&&good;
                fprintf(output,"WINDOWS_LUA_TEXTURE name=%s element=%u slot=%u texture=%s address=%u min=%u mip=%u mag=%u project=%u\n",name,element,t.first,t.second->cName.c_str(),u32(address),u32(min),u32(mip),u32(mag),u32(projected));
            }
            if(pass&&pass->constants)for(u32 i=0;i<pass->constants->table.size();++i){
                const R_constant* c=pass->constants->table[i]._get();
                const u32 ps=(c->destination&RC_dest_pixel)?u32(c->ps.index):u32(-1),vs=(c->destination&RC_dest_vertex)?u32(c->vs.index):u32(-1),sampler=c->type==RC_sampler?u32(c->samp.index):u32(-1);
                fprintf(output,"WINDOWS_LUA_CONSTANT name=%s element=%u uniform=%s type=%u destination=%u ps=%u vs=%u sampler=%u handler=%u\n",name,element,c->name.c_str(),u32(c->type),u32(c->destination),ps,vs,sampler,c->handler?1u:0u);
            }
            valid=valid&&good;++elements;fflush(output);
        }
    }
    virtual void OnFrame() {
        if(requested_quit)return;
        if(GetTickCount()-started>120000){quit(false);return;}
        if(!Device.b_is_Ready||!Device.Resources||!Device.Resources->LSVM||!g_pGamePersistent)return;
        ++frames;
        if(!inspected){
            inspected=true;fprintf(output,"WINDOWS_LUA_READY frame=%u vm=1 persistent=1\n",frames);fflush(output);
            IDirect3DStateBlock9* saved=NULL;
            bool good=SUCCEEDED(HW.pDevice->CreateStateBlock(D3DSBT_ALL,&saved))&&saved;
            valid=valid&&good;
            if(good){material("effects\\lightplanes",2);material("selflight",5);valid=SUCCEEDED(saved->Apply())&&valid;saved->Release();}
        }
        if(frames==60)quit(inspected&&elements==7);
    }
};
renderer_observer& observer(){static renderer_observer value;return value;}
}
void owned_windows_renderer_begin()
{
    renderer_observer& value=observer();
    value.output=fopen("renderer_lua_reference.txt","wt");
    if(!value.output){value.valid=false;PostQuitMessage(7);return;}
    value.started=GetTickCount();
    fprintf(value.output,"WINDOWS_LUA_BEGIN device=%u resources=%u persistent=%u\n",Device.b_is_Ready?1u:0u,Device.Resources?1u:0u,g_pGamePersistent?1u:0u);fflush(value.output);
    Device.seqFrame.Add(&value,REG_PRIORITY_LOW);
}
void owned_windows_renderer_finish()
{
    renderer_observer& value=observer();
    const bool good=value.valid&&value.requested_quit&&value.frames==60&&value.elements==7&&Device.Resources==NULL&&g_pGamePersistent==NULL;
    if(value.output){fprintf(value.output,"WINDOWS_LUA_FINISH valid=%u frames=%u elements=%u resources_cleared=%u persistent_cleared=%u\n",good?1u:0u,value.frames,value.elements,Device.Resources==NULL?1u:0u,g_pGamePersistent==NULL?1u:0u);fclose(value.output);value.output=NULL;}
}
