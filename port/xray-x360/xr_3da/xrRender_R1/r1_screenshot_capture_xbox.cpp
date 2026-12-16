#include "../../xrCore/xrCore.h"
#ifdef _XBOX
#include "r1_screenshot_capture_xbox.h"
#include <xgraphics.h>
namespace {
template<class T>void release(T*& p){if(p){p->Release();p=NULL;}}
bool valid_extent(u32 w,u32 h){return w&&h&&w<=65535&&h<=65535&&h<=0xffffffffu/4/w;}
}
HRESULT xr_r1_screenshot_capture_xbox(IDirect3DDevice9* device,xr_vector<u32>& output,u32& width,u32& height)
{
    if(!device)return E_INVALIDARG;
    IDirect3DSurface9* target=NULL;HRESULT hr=device->GetRenderTarget(0,&target);if(FAILED(hr))return hr;
    if(!target)return E_FAIL;D3DSURFACE_DESC desc;hr=target->GetDesc(&desc);release(target);if(FAILED(hr))return hr;
    if(!valid_extent(desc.Width,desc.Height)||(desc.Format!=D3DFMT_X8R8G8B8&&desc.Format!=D3DFMT_A8R8G8B8))return D3DERR_INVALIDCALL;
    IDirect3DTexture9* texture=NULL;hr=device->CreateTexture(desc.Width,desc.Height,1,0,desc.Format,D3DPOOL_DEFAULT,&texture,NULL);if(FAILED(hr))return hr;
    if(!texture)return E_OUTOFMEMORY;const D3DRECT region={0,0,LONG(desc.Width),LONG(desc.Height)};
    hr=device->Resolve(D3DRESOLVE_RENDERTARGET0,&region,texture,NULL,0,0,NULL,1.f,0,NULL);
    xr_vector<u32> image;
    if(SUCCEEDED(hr)){
        device->BlockUntilIdle();D3DLOCKED_RECT lock;ZeroMemory(&lock,sizeof(lock));hr=texture->LockRect(0,&lock,NULL,D3DLOCK_READONLY);
        if(SUCCEEDED(hr)){
            if(lock.pBits){image.resize(desc.Width*desc.Height);XGUntileSurface(&image[0],desc.Width*4,NULL,lock.pBits,desc.Width,desc.Height,NULL,4);}else hr=E_FAIL;
            const HRESULT unlocked=texture->UnlockRect(0);if(SUCCEEDED(hr))hr=unlocked;
        }
    }
    release(texture);if(FAILED(hr))return hr;
    output.swap(image);width=desc.Width;height=desc.Height;return S_OK;
}
HRESULT xr_r1_screenshot_front_xbox(IDirect3DDevice9* device,xr_vector<u32>& output,u32& width,u32& height)
{
    if(!device)return E_INVALIDARG;
    IDirect3DTexture9* front=NULL;HRESULT hr=device->GetFrontBuffer(&front);if(FAILED(hr))return hr;
    if(!front)return E_FAIL;D3DSURFACE_DESC desc;hr=front->GetLevelDesc(0,&desc);
    if(FAILED(hr)){release(front);return hr;}
    const bool little=desc.Format==D3DFMT_LE_X8R8G8B8||desc.Format==D3DFMT_LE_A8R8G8B8;
    if(!valid_extent(desc.Width,desc.Height)||(!little&&desc.Format!=D3DFMT_X8R8G8B8&&desc.Format!=D3DFMT_A8R8G8B8)){release(front);return D3DERR_INVALIDCALL;}
    device->BlockUntilIdle();D3DLOCKED_RECT lock;ZeroMemory(&lock,sizeof(lock));hr=front->LockRect(0,&lock,NULL,D3DLOCK_READONLY);
    xr_vector<u32> image;
    if(SUCCEEDED(hr)){
        if(lock.pBits){
            image.resize(desc.Width*desc.Height);XGUntileSurface(&image[0],desc.Width*4,NULL,lock.pBits,desc.Width,desc.Height,NULL,4);
            // Native textures use GPUENDIAN_8IN32, but the SDK's presented
            // texture can use GPUENDIAN_NONE. Normalize only those explicit
            // LE formats; no global reader swap or guessed color swizzle.
            if(little)for(u32 i=0;i<image.size();++i){const u32 c=image[i];image[i]=(c>>24)|((c>>8)&0x0000ff00u)|((c<<8)&0x00ff0000u)|(c<<24);}
        }else hr=E_FAIL;
        const HRESULT unlocked=front->UnlockRect(0);if(SUCCEEDED(hr))hr=unlocked;
    }
    release(front);if(FAILED(hr))return hr;
    output.swap(image);width=desc.Width;height=desc.Height;return S_OK;
}

HRESULT xr_r1_screenshot_encode_xbox(IDirect3DDevice9* device,const xr_vector<u32>& image,u32 width,u32 height,bool gamesave,ID3DXBuffer** output)
{
    if(!device||!output||*output||!valid_extent(width,height)||image.size()!=width*height)return E_INVALIDARG;
    IDirect3DTexture9* source=NULL,*small=NULL;IDirect3DSurface9* from=NULL,*to=NULL;ID3DXBuffer* encoded=NULL;
    HRESULT hr=device->CreateTexture(width,height,1,0,D3DFMT_LIN_A8R8G8B8,D3DPOOL_DEFAULT,&source,NULL);
    if(SUCCEEDED(hr)&&!source)hr=E_OUTOFMEMORY;
    if(SUCCEEDED(hr)){
        D3DLOCKED_RECT lock;ZeroMemory(&lock,sizeof(lock));hr=source->LockRect(0,&lock,NULL,0);
        if(SUCCEEDED(hr)){
            if(!lock.pBits||lock.Pitch<width*4)hr=E_FAIL;
            else for(u32 y=0;y<height;++y)memcpy(static_cast<u8*>(lock.pBits)+y*lock.Pitch,&image[y*width],width*4);
            const HRESULT unlocked=source->UnlockRect(0);if(SUCCEEDED(hr))hr=unlocked;
        }
    }
    if(SUCCEEDED(hr)&&gamesave){
        hr=source->GetSurfaceLevel(0,&from);if(SUCCEEDED(hr)&&!from)hr=E_FAIL;
        if(SUCCEEDED(hr))hr=device->CreateTexture(128,128,1,0,D3DFMT_DXT1,D3DPOOL_DEFAULT,&small,NULL);
        if(SUCCEEDED(hr)&&!small)hr=E_OUTOFMEMORY;
        if(SUCCEEDED(hr))hr=small->GetSurfaceLevel(0,&to);if(SUCCEEDED(hr)&&!to)hr=E_FAIL;
        if(SUCCEEDED(hr))hr=D3DXLoadSurfaceFromSurface(to,NULL,NULL,from,NULL,NULL,D3DX_DEFAULT,0);
    }
    if(SUCCEEDED(hr))hr=D3DXSaveTextureToFileInMemory(&encoded,gamesave?D3DXIFF_DDS:D3DXIFF_JPG,gamesave?small:source,NULL);
    if(SUCCEEDED(hr)&&!encoded)hr=E_FAIL;
    release(to);release(from);release(small);release(source);
    if(FAILED(hr)){release(encoded);return hr;}*output=encoded;return S_OK;
}
#endif
