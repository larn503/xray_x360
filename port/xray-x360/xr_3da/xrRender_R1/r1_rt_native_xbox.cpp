#include "../stdafx.h"
#ifdef _XBOX
#include <xgraphics.h>
#include "r1_rt_native_xbox.h"
#include "r1_rt_store_xbox.h"

namespace {
xrR1TargetStore* store=NULL;
bool check(HRESULT hr,LPCSTR name){if(SUCCEEDED(hr))return true;Msg("XBOX_R1_RT_ERROR operation=%s hr=%08x",name,u32(hr));return false;}
bool fail_store(LPCSTR name){Msg("XBOX_R1_RT_ERROR operation=%s store_operation=%s hr=%08x",name,store?store->last_operation():"absent",store?u32(store->last_error()):u32(E_UNEXPECTED));return false;}
bool disjoint(u32 a,u32 na,u32 b,u32 nb){return a+na<=b||b+nb<=a;}
}
void xr_r1_rt_shutdown_xbox()
{
    if(store){Msg("XBOX_R1_RT_DETACH count=%u",store->count());store->shutdown();xr_delete(store);}
}
bool xr_r1_rt_create_xbox(unsigned w,unsigned h,D3DFORMAT format,IDirect3DSurface9** surface,IDirect3DTexture9** image)
{
    if(!surface||!image||*surface||*image||!HW.pDevice||!HW.pBaseRT||!HW.pBaseZB||!w||!h)return check(E_INVALIDARG,"create_resource");
    if(format!=D3DFMT_X8R8G8B8&&format!=D3DFMT_A8R8G8B8)return check(E_INVALIDARG,"create_format");
    D3DSURFACE_DESC color,depth;if(!check(HW.pBaseRT->GetDesc(&color),"base_desc")||!check(HW.pBaseZB->GetDesc(&depth),"depth_desc"))return false;
    const u32 tiles=XGSurfaceSize(w,h,format,D3DMULTISAMPLE_NONE),mainTiles=XGSurfaceSize(color.Width,color.Height,color.Format,color.MultiSampleType),depthTiles=XGSurfaceSize(depth.Width,depth.Height,depth.Format,depth.MultiSampleType);
    const u32 base=HW.pBaseRT->ColorInfo.ColorBase,z=HW.pBaseZB->DepthInfo.DepthBase;
    if(w>color.Width||h>color.Height||color.MultiSampleType!=D3DMULTISAMPLE_NONE||!tiles||tiles>mainTiles||base+mainTiles>GPU_EDRAM_TILES||z+depthTiles>GPU_EDRAM_TILES||!disjoint(base,mainTiles,z,depthTiles))return check(E_INVALIDARG,"create_edram_range");
    if(!store){store=xr_new<xrR1TargetStore>();if(!store->initialize(HW.pDevice,HW.pBaseRT)){fail_store("initialize");xr_r1_rt_shutdown_xbox();return false;}}
    D3DSURFACE_PARAMETERS params;ZeroMemory(&params,sizeof(params));params.Base=base;
    bool ok=check(HW.pDevice->CreateTexture(w,h,1,0,format,D3DPOOL_DEFAULT,image,NULL),"create_texture")&&check(HW.pDevice->CreateRenderTarget(w,h,format,D3DMULTISAMPLE_NONE,0,FALSE,surface,&params),"create_surface");
    if(ok)ok=(*surface)->ColorInfo.ColorBase==base&&store->add(*surface,*image);
    if(!ok){fail_store("register");_RELEASE(*surface);_RELEASE(*image);if(store->count()==1)xr_r1_rt_shutdown_xbox();return false;}
    Msg("XBOX_R1_RT_CREATE width=%u height=%u format=%08x base=%u tiles=%u registered=%u",w,h,u32(format),base,tiles,store->count());return true;
}
void xr_r1_rt_destroy_xbox(IDirect3DSurface9* surface)
{
    if(!store||!surface)return;bool ok=store->remove(surface);if(!ok)fail_store("unregister");R_ASSERT2(ok,"R1 RT unregister of active/pending/unregistered resource");
    if(ok&&store->count()==1)xr_r1_rt_shutdown_xbox();
}
namespace {
bool set_target(IDirect3DSurface9* surface,IDirect3DSurface9* depth,bool restoreColor)
{
    bool ok=store&&store->prepare(surface,restoreColor);
    if(!ok)fail_store("prepare");
    R_ASSERT2(ok,"R1 RT save/reload transition failed");
    if(!ok)return false;
    RCache.set_ZB(NULL);RCache.set_RT(surface);RCache.set_ZB(depth);
    ok=store->commit(surface);if(!ok)fail_store("commit");R_ASSERT2(ok,"R1 RT transition physical target mismatch");
    return ok;
}
}
void xr_r1_rt_set_xbox(IDirect3DSurface9* surface,IDirect3DSurface9* depth)
{
    set_target(surface,depth,true);
}
void xr_r1_rt_clear_color_xbox(IDirect3DSurface9* surface,IDirect3DSurface9* depth,D3DCOLOR color)
{
    // The destination is cleared immediately. The outgoing color still needs its snapshot.
    D3DSURFACE_DESC desc;
    const bool full = SUCCEEDED(surface->GetDesc(&desc));
    if (!set_target(surface,depth,!full))
        return;
    D3DVIEWPORT9 previous;
    HW.pDevice->GetViewport(&previous);
    const bool changeViewport = full &&
        (previous.X || previous.Y || previous.Width != desc.Width || previous.Height != desc.Height);
    if (changeViewport) {
        const D3DVIEWPORT9 viewport = {0,0,desc.Width,desc.Height,0,1};
        HW.pDevice->SetViewport(&viewport);
    }
    HW.pDevice->Clear(0,NULL,D3DCLEAR_TARGET,color,1.f,0);
    if (changeViewport)
        HW.pDevice->SetViewport(&previous);
}
#endif
