#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "ResourceManager.h"
#include "render.h"
#include "HW.h"
#include "../xbox360/runtime/render/dds-timing.inc"
#include "texture_format_discovery.h"
#include "texture_sequence_xbox.h"
#include "texture_theora_xbox.h"
#ifdef XR_R1_STATIC_SCENE
#include "xrRender_R1/r1_texture_dds_xbox.h"
#endif

void xr_alife_dds_loaded(CTexture*);

void CTexture::Preload()
{
    m_bumpmap = Device.Resources->m_textures_description.GetBumpName(cName);
    m_material = Device.Resources->m_textures_description.GetMaterial(cName);
}

void CTexture::Load()
{
    if (flags.bLoaded) return;
    flags.bUser = false;
    flags.MemoryUsage = 0;
    desc_cache = NULL;
    if (0 == stricmp(*cName, "$null")) {
        flags.bLoaded = true;
        PostLoad();
        return;
    }
    if (strstr(*cName, "$user$")) {
        flags.bUser = true;
        flags.bLoaded = true;
        PostLoad();
        return;
    }

    string_path filename;
    const xr_texture_format::kind format=xr_texture_format::discover(FS,*cName,filename);
    if(format==xr_texture_format::avi) {
        ::Debug.fatal(DEBUG_INFO,"TEXTURE_FORMAT_UNAVAILABLE format=avi texture=%s",*cName);
        return;
    }
    if(format==xr_texture_format::ogm) {
        const char* reason="unset";bool loaded=false;
        {
            xr_texture_theora::resources pending;
            loaded=xr_texture_theora::load(HW.pDevice,filename,Device.dwTimeContinual,pending,reason);
            if(loaded) {
                R_ASSERT2(!pTheora && !pSurface && seqDATA.empty(),"Movie commit requires unloaded texture");
                pTheora=pending.video;pending.video=NULL;
                pSurface=pending.texture;pending.texture=NULL;
                flags.MemoryUsage=pending.bytes;
                m_play_time=0xffffffffu;
                flags.bLoaded=true;
            }
        }
        if(!loaded){::Debug.fatal(DEBUG_INFO,"TEXTURE_MOVIE_FAILED reason=%s texture=%s",reason,*cName);return;}
        if (strstr(Core.Params,"-xbox_movie_memory_audit"))
            Msg("XBOX_MOVIE_TEXTURE_OPEN name=%s surface_bytes=%u frame=%u",*cName,flags.MemoryUsage,Device.dwFrame);
        PostLoad();return;
    }
    if(format==xr_texture_format::sequence) {
        const char* reason="unset";bool loaded=false;
        {
            xr_texture_sequence::resources pending;
            loaded=xr_texture_sequence::load(HW.pDevice,filename,pending,reason);
            if(loaded) {
                R_ASSERT2(seqDATA.empty() && !pSurface,"Sequence commit requires an unloaded texture");
                seqDATA.swap(pending.frames);
                seqMSPF=pending.ms;
                flags.seqCycles=pending.cycled;
                flags.MemoryUsage=pending.source_bytes;
                flags.bLoaded=true;
            }
        }
        // Failed transaction's reader/temporary COM/CPU resources died above.
        if(!loaded) { ::Debug.fatal(DEBUG_INFO,"TEXTURE_SEQUENCE_FAILED reason=%s texture=%s",reason,*cName);return; }
        PostLoad();
        return;
    }

    // Preserve ordinary renderer DDS lookup and retryable absent surfaces.
    u32 bytes = 0;
#ifdef XR_R1_STATIC_SCENE
    IDirect3DBaseTexture9* loaded = xr_r1_texture_load_renderer_xbox(*cName, bytes);
#else
    IDirect3DBaseTexture9* loaded = ::Render->texture_load(*cName, bytes);
#endif
    if (!loaded) return;
    if(bytes>xr_texture_sequence::max_source_memory) {
        loaded->Release();::Debug.fatal(DEBUG_INFO,"TEXTURE_MEMORY_COUNTER_OVERFLOW texture=%s",*cName);return;
    }
    pSurface = loaded;
    flags.MemoryUsage = bytes;
    flags.bLoaded = true;
    PostLoad();
    xr_alife_dds_loaded(this);
}

void CTexture::Unload()
{
    const bool closing_movie = pTheora != NULL;
    const u32 movie_bytes = flags.MemoryUsage;
    flags.bLoaded = false;
    flags.MemoryUsage = 0;
    desc_cache = NULL;
    if(pTheora && pSurface)pSurface->BlockUntilNotBusy();
    xr_delete(pTheora);
    // Sequence surfaces are owned exactly once by seqDATA; pSurface borrows.
    if(!seqDATA.empty())pSurface=NULL;
    for (u32 i = 0; i < seqDATA.size(); ++i) _RELEASE(seqDATA[i]);
    seqDATA.clear();
    u32 gpu_refs=0;
    if (closing_movie && pSurface) {
        gpu_refs=pSurface->Release();
        pSurface=NULL;
    } else {
        _RELEASE(pSurface);
    }
    if (closing_movie && strstr(Core.Params,"-xbox_movie_memory_audit"))
        Msg("XBOX_MOVIE_TEXTURE_CLOSE name=%s surface_bytes=%u decoder=%u gpu_refs=%u frame=%u",
            *cName,movie_bytes,pTheora!=NULL,gpu_refs,Device.dwFrame);
    seqMSPF=0;
    flags.seqCycles=false;
    bind = fastdelegate::FastDelegate1<u32>(this, &CTexture::apply_load);
}

void CTexture::PostLoad()
{
    bind = fastdelegate::FastDelegate1<u32>(this,
        pTheora?&CTexture::apply_theora:seqDATA.empty()?&CTexture::apply_normal:&CTexture::apply_seq);
}

void __stdcall CTexture::apply_theora(u32 stage)
{
    const char* reason="unset";bool changed=false;
    if(!pTheora || !pSurface || pSurface->GetType()!=D3DRTYPE_TEXTURE ||
        !xr_texture_theora::update(*pTheora,static_cast<IDirect3DTexture9*>(pSurface),
            m_play_time!=0xffffffffu?m_play_time:Device.dwTimeContinual,changed,reason)) {
        Unload();::Debug.fatal(DEBUG_INFO,"TEXTURE_MOVIE_UPDATE_FAILED reason=%s texture=%s",reason,*cName);return;
    }
    CHK_DX(HW.pDevice->SetTexture(stage,pSurface));
}

void CTexture::video_Play(BOOL looped,u32 time)
{
    if(pTheora){m_play_time=time;pTheora->Play(looped,time!=0xffffffffu?time:Device.dwTimeContinual);}
}
void CTexture::video_Pause(BOOL state){if(pTheora)pTheora->Pause(state);}
void CTexture::video_Stop(){if(pTheora)pTheora->Stop();}
BOOL CTexture::video_IsPlaying(){return pTheora?pTheora->IsPlaying():FALSE;}

void __stdcall CTexture::apply_load(u32 stage)
{
    if (!flags.bLoaded) {
        dds_timing::Scope cost(dds_timing::FirstBind);
        Load();
    }
    if (flags.bLoaded) bind(stage);
    else CHK_DX(HW.pDevice->SetTexture(stage, NULL));
}

void __stdcall CTexture::apply_seq(u32 stage)
{
    unsigned index=0;
    const bool valid=xr_texture_sequence::frame(Device.dwTimeContinual,seqMSPF,seqDATA.size(),!!flags.seqCycles,index);
    R_ASSERT2(valid,"Invalid loaded texture sequence state");
    if(!valid)return;
    pSurface=seqDATA[index];
    CHK_DX(HW.pDevice->SetTexture(stage,pSurface));
}

#include "../xbox360/runtime/render/r1-bind-spike-native.inc"
#endif
