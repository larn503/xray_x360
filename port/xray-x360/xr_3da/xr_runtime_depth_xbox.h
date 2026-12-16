#ifndef XR_RUNTIME_DEPTH_XBOX_H
#define XR_RUNTIME_DEPTH_XBOX_H
#ifdef _XBOX
#include <d3d9.h>
#include <xgraphics.h>
// Actual D24S8 resolve/readback calibrated by depth_readback_probe. No draw or
// physics state is synthesized. The caller owns the output and persistence.
inline bool xr_runtime_capture_depth(IDirect3DDevice9* device,unsigned width,unsigned height,
    DWORD* pixels,unsigned capacity,HRESULT& error,ULONG& released_refs)
{
    released_refs=0;
    if(!device||!pixels||!width||!height||width>1280||height>720||capacity<width*height){error=E_INVALIDARG;return false;}
    IDirect3DTexture9* texture=NULL;
    error=device->CreateTexture(width,height,1,0,D3DFMT_D24S8,D3DPOOL_DEFAULT,&texture,NULL);
    if(FAILED(error)||!texture)return false;
    bool valid=false;
    do {
        error=device->Resolve(D3DRESOLVE_DEPTHSTENCIL,NULL,texture,NULL,0,0,NULL,1.f,0,NULL);
        if(FAILED(error))break;
        device->BlockUntilIdle();D3DLOCKED_RECT locked;
        error=texture->LockRect(0,&locked,NULL,D3DLOCK_READONLY);if(FAILED(error))break;
        XGUntileSurface(pixels,width*4,NULL,locked.pBits,width,height,NULL,4);
        error=texture->UnlockRect(0);valid=SUCCEEDED(error);
    } while(false);
    released_refs=texture->Release();
    if(released_refs){error=E_FAIL;return false;}
    return valid;
}
#endif
#endif
