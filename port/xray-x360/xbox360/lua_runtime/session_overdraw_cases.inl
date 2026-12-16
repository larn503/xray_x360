// Test-only actual Device diagnostic cases, shared by native and real Windows
// engine observers. Callers provide ov_trace; no game/renderer replacement.
#include <stdio.h>
#ifdef _XBOX
#include <xgraphics.h>
#include "../../xr_3da/overdraw_program_xbox.inl"
#endif

static bool ov_dx(HRESULT status,LPCSTR operation)
{
    if(SUCCEEDED(status))return true;
    char row[256];sprintf_s(row,"OVERDRAW_ERROR operation=%s result=%08x\n",operation,u32(status));ov_trace(row);return false;
}
template<class T>static void ov_release(T*& p){if(p){p->Release();p=NULL;}}
static void ov_le32(u8* p,u32 v){for(u32 i=0;i<4;++i)p[i]=u8((v>>(i*8))&255u);}
static bool ov_save(LPCSTR name,const xr_vector<u32>& image)
{
    const u32 w=64,h=48;xr_vector<u8> bytes(54+w*h*4,0);
    bytes[0]='B';bytes[1]='M';ov_le32(&bytes[2],u32(bytes.size()));ov_le32(&bytes[10],54);
    ov_le32(&bytes[14],40);ov_le32(&bytes[18],w);ov_le32(&bytes[22],h);bytes[26]=1;bytes[28]=32;ov_le32(&bytes[34],w*h*4);
    for(u32 y=0;y<h;++y)for(u32 x=0;x<w;++x)ov_le32(&bytes[54+((h-1-y)*w+x)*4],image[y*w+x]);
    HANDLE file=CreateFileA(name,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return false;
    DWORD size=0;bool good=WriteFile(file,&bytes[0],u32(bytes.size()),&size,NULL)&&size==bytes.size();
    good=FlushFileBuffers(file)&&good;good=CloseHandle(file)&&good;return good;
}
static bool ov_quad(IDirect3DDevice9* gpu,float z)
{
    FVF::TL v[4];v[0].set(0.f,48.f,z,1.f,0xffffffff,0,0);v[1].set(0.f,0.f,z,1.f,0xffffffff,0,0);
    v[2].set(64.f,48.f,z,1.f,0xffffffff,0,0);v[3].set(64.f,0.f,z,1.f,0xffffffff,0,0);
    return ov_dx(gpu->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,v,sizeof(FVF::TL)),"count_quad");
}
static bool ov_count(IDirect3DDevice9* gpu)
{
#ifdef _XBOX
    xr_overdraw_program_xbox pass;if(!pass.bind())return false;
#else
    if(!ov_dx(gpu->SetVertexShader(NULL),"count_vs")||!ov_dx(gpu->SetPixelShader(NULL),"count_ps")||
       !ov_dx(gpu->SetFVF(FVF::F_TL),"count_fvf"))return false;
#endif
    if(!ov_dx(gpu->SetRenderState(D3DRS_SCISSORTESTENABLE,TRUE),"scissor_on"))return false;
    bool good=true;
    for(u32 band=0;band<14&&good;++band){
        RECT rectangle={LONG(band*4),0,LONG((band+1)*4),48};
        good=ov_dx(gpu->SetScissorRect(&rectangle),"scissor_band");
        for(u32 i=0;i<band&&good;++i)good=ov_quad(gpu,.25f);
        for(u32 i=0;i<3&&good;++i)good=ov_quad(gpu,.75f);
    }
    return ov_dx(gpu->SetRenderState(D3DRS_SCISSORTESTENABLE,FALSE),"scissor_off")&&good;
}
static bool ov_case(u32 mode,u32 seed,LPCSTR file)
{
    IDirect3DDevice9* gpu=HW.pDevice;
    if(!gpu||!Device.Resources)return false;
    IDirect3DStateBlock9* saved=NULL;IDirect3DSurface9 *old_target=NULL,*old_depth=NULL,*target=NULL,*depth=NULL;
#ifdef _XBOX
    IDirect3DTexture9* readback=NULL;
#else
    IDirect3DSurface9* readback=NULL;
#endif
    const u32 old_w=Device.dwWidth,old_h=Device.dwHeight;const BOOL old_mode=HW.Caps.SceneMode;
    RCache.OnFrameEnd();
    bool good=ov_dx(gpu->CreateStateBlock(D3DSBT_ALL,&saved),"save_state")&&saved&&
        ov_dx(gpu->GetRenderTarget(0,&old_target),"save_target")&&
        ov_dx(gpu->GetDepthStencilSurface(&old_depth),"save_depth");
    if(good)good=ov_dx(gpu->CreateRenderTarget(64,48,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&target,NULL),"create_target")&&
        ov_dx(gpu->CreateDepthStencilSurface(64,48,D3DFMT_D24S8,D3DMULTISAMPLE_NONE,0,FALSE,&depth,NULL),"create_depth");
#ifdef _XBOX
    if(good)good=ov_dx(gpu->CreateTexture(64,48,1,0,D3DFMT_A8R8G8B8,D3DPOOL_DEFAULT,&readback,NULL),"create_readback");
#else
    if(good)good=ov_dx(gpu->CreateOffscreenPlainSurface(64,48,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&readback,NULL),"create_readback");
#endif
    D3DVIEWPORT9 view={0,0,64,48,0,1};
    if(good)good=ov_dx(gpu->SetRenderTarget(0,target),"target")&&ov_dx(gpu->SetDepthStencilSurface(depth),"depth")&&ov_dx(gpu->SetViewport(&view),"viewport");
    Device.dwWidth=64;Device.dwHeight=48;HW.Caps.SceneMode=mode;
    const D3DRENDERSTATETYPE states[]={D3DRS_ZENABLE,D3DRS_ZFUNC,D3DRS_ZWRITEENABLE,D3DRS_ALPHABLENDENABLE,D3DRS_ALPHATESTENABLE,D3DRS_CULLMODE,D3DRS_COLORWRITEENABLE,D3DRS_SCISSORTESTENABLE};
    const DWORD values[]={TRUE,D3DCMP_LESS,FALSE,FALSE,FALSE,D3DCULL_NONE,15,FALSE};
    for(u32 i=0;i<8&&good;++i)good=ov_dx(gpu->SetRenderState(states[i],values[i]),"initial_state");
#ifndef _XBOX
    if(good)good=ov_dx(gpu->SetRenderState(D3DRS_LIGHTING,FALSE),"lighting_off")&&ov_dx(gpu->SetRenderState(D3DRS_FOGENABLE,FALSE),"fog_off")&&
        ov_dx(gpu->SetTextureStageState(0,D3DTSS_COLOROP,D3DTOP_MODULATE),"color_op")&&
        ov_dx(gpu->SetTextureStageState(0,D3DTSS_COLORARG1,D3DTA_TEXTURE),"color_arg1")&&
        ov_dx(gpu->SetTextureStageState(0,D3DTSS_COLORARG2,D3DTA_DIFFUSE),"color_arg2")&&
        ov_dx(gpu->SetTextureStageState(0,D3DTSS_ALPHAOP,D3DTOP_SELECTARG1),"alpha_op")&&
        ov_dx(gpu->SetTextureStageState(0,D3DTSS_ALPHAARG1,D3DTA_DIFFUSE),"alpha_arg1")&&
        ov_dx(gpu->SetTextureStageState(1,D3DTSS_COLOROP,D3DTOP_DISABLE),"stage1_off");
#endif
    if(good)good=ov_dx(gpu->Clear(0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER|D3DCLEAR_STENCIL,0xff123456,.5f,seed),"clear")&&
        ov_dx(gpu->BeginScene(),"begin_scene");
    if(good){
        Device.overdrawBegin();good=ov_count(gpu);Device.overdrawEnd();
        DWORD enabled=1;good=ov_dx(gpu->GetRenderState(D3DRS_STENCILENABLE,&enabled),"stencil_query")&&enabled==FALSE&&good;
        good=ov_dx(gpu->EndScene(),"end_scene")&&good;
    }
    xr_vector<u32> image(64*48,0);D3DLOCKED_RECT locked;ZeroMemory(&locked,sizeof(locked));
#ifdef _XBOX
    const D3DRECT rectangle={0,0,64,48};
    if(good)good=ov_dx(gpu->Resolve(D3DRESOLVE_RENDERTARGET0,&rectangle,readback,NULL,0,0,NULL,1.f,0,NULL),"resolve");
    if(good){gpu->BlockUntilIdle();good=ov_dx(readback->LockRect(0,&locked,NULL,D3DLOCK_READONLY),"readback_lock");}
    if(good){good=locked.pBits!=NULL;if(good)XGUntileSurface(&image[0],64*4,NULL,locked.pBits,64,48,NULL,4);good=ov_dx(readback->UnlockRect(0),"readback_unlock")&&good;}
#else
    if(good)good=ov_dx(gpu->GetRenderTargetData(target,readback),"readback_copy")&&ov_dx(readback->LockRect(&locked,NULL,D3DLOCK_READONLY),"readback_lock");
    if(good){good=locked.pBits!=NULL;if(good)for(u32 y=0;y<48;++y)CopyMemory(&image[y*64],(u8*)locked.pBits+y*locked.Pitch,64*4);good=ov_dx(readback->UnlockRect(),"readback_unlock")&&good;}
#endif
    if(good)good=ov_save(file,image);
    RCache.OnFrameEnd();
    if(old_target)good=ov_dx(gpu->SetRenderTarget(0,old_target),"restore_target")&&good;
    good=ov_dx(gpu->SetDepthStencilSurface(old_depth),"restore_depth")&&good;
    if(saved)good=ov_dx(saved->Apply(),"restore_state")&&good;
    Device.dwWidth=old_w;Device.dwHeight=old_h;HW.Caps.SceneMode=old_mode;
    ov_release(saved);ov_release(readback);ov_release(depth);ov_release(target);ov_release(old_depth);ov_release(old_target);
    char row[256];sprintf_s(row,"OVERDRAW_CASE mode=%u seed=%u valid=%u file=%s\n",mode,seed,good?1u:0u,file);ov_trace(row);
    return good;
}
