#pragma once
#ifdef _XBOX
#include "xrTheora_Surface.h"

namespace xr_texture_theora {
inline bool fail(const char*& reason,const char* value){reason=value;return false;}
struct resources {
    CTheoraSurface* video;
    IDirect3DTexture9* texture;
    u32 bytes;
    resources():video(NULL),texture(NULL),bytes(0){}
    ~resources(){if(texture){texture->BlockUntilNotBusy();texture->Release();}xr_delete(video);}
private:
    resources(const resources&);
    resources& operator=(const resources&);
};

inline bool locked_bounds(IDirect3DTexture9* texture,const D3DLOCKED_RECT& locked,
    u32& pitch,u32& capacity,const char*& reason)
{
    D3DSURFACE_DESC desc;texture->GetLevelDesc(0,&desc);
    if(!locked.pBits || locked.Pitch<=0 || (locked.Pitch&3) || !desc.Width || !desc.Height ||
        desc.Width>2048 || desc.Height>2048 || desc.Format!=D3DFMT_LIN_A8R8G8B8 ||
        u32(locked.Pitch)/4<desc.Width || u32(locked.Pitch)/4>8192 ||
        u64(u32(locked.Pitch)/4)*desc.Height>0x7fffffffu)
        return fail(reason,"movie_lock_bounds");
    pitch=u32(locked.Pitch)/4;capacity=pitch*desc.Height;return true;
}

inline bool load(IDirect3DDevice9* device,LPCSTR filename,u32 clock,resources& output,const char*& reason)
{
    if(!device || !filename || !*filename || output.video || output.texture || output.bytes)
        return fail(reason,"movie_request");
    resources pending;pending.video=xr_new<CTheoraSurface>();
    if(!pending.video->Load(filename)){reason=pending.video->NativeError();return false;}
    const u32 w=pending.video->Width(false),h=pending.video->Height(false);
    if(!w || !h || w>2048 || h>2048 || u64(w)*h*4>0x0fffffffu)
        return fail(reason,"movie_texture_size");
    HRESULT status=device->CreateTexture(w,h,1,D3DUSAGE_CPU_CACHED_MEMORY,
        D3DFMT_LIN_A8R8G8B8,D3DPOOL_DEFAULT,&pending.texture,NULL);
    if(FAILED(status) || !pending.texture)return fail(reason,"movie_texture_create");
    D3DLOCKED_RECT locked;ZeroMemory(&locked,sizeof(locked));
    status=pending.texture->LockRect(0,&locked,NULL,0);
    if(FAILED(status))return fail(reason,"movie_texture_lock");
    u32 pitch=0,capacity=0;bool ok=locked_bounds(pending.texture,locked,pitch,capacity,reason);
    if(ok){u32* pixels=static_cast<u32*>(locked.pBits);for(u32 i=0;i<capacity;++i)pixels[i]=0xff108080u;}
    status=pending.texture->UnlockRect(0);
    if(!ok)return false;
    if(FAILED(status))return fail(reason,"movie_texture_unlock");
    pending.video->Play(TRUE,clock);
    if(!pending.video->Valid() || !pending.video->IsPlaying()){reason=pending.video->NativeError();return false;}
    output.video=pending.video;pending.video=NULL;
    output.texture=pending.texture;pending.texture=NULL;
    output.bytes=w*h*4;reason="ok";return true;
}

inline bool update(CTheoraSurface& video,IDirect3DTexture9* texture,u32 clock,
    bool& changed,const char*& reason)
{
    changed=false;
    if(!texture || !video.Valid())return fail(reason,"movie_update_state");
    changed=!!video.Update(clock);
    if(!video.Valid()){reason=video.NativeError();return false;}
    if(!changed){reason=video.NativeError();return !strcmp(reason,"unchanged") || !strcmp(reason,"stopped") || !strcmp(reason,"paused");}
    texture->BlockUntilNotBusy();
    D3DLOCKED_RECT locked;ZeroMemory(&locked,sizeof(locked));
    HRESULT status=texture->LockRect(0,&locked,NULL,0);
    if(FAILED(status))return fail(reason,"movie_texture_lock");
    u32 pitch=0,capacity=0;int count=0;
    bool ok=locked_bounds(texture,locked,pitch,capacity,reason);
    if(ok){ok=!!video.NativeDecompressChecked(static_cast<u32*>(locked.pBits),pitch,capacity,count);reason=video.NativeError();}
    status=texture->UnlockRect(0);
    if(!ok)return false;
    if(FAILED(status))return fail(reason,"movie_texture_unlock");
    reason="ok";return true;
}
}
#endif
