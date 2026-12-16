#pragma once
#include <d3d9.h>

// Private renderer utility. No CBackend state or borrowed scene resources owned.
class xrR1TargetReload
{
    IDirect3DDevice9* device;
    IDirect3DVertexShader9* vertex;
    IDirect3DPixelShader9* pixel;
    IDirect3DVertexDeclaration9* declaration;
    IDirect3DVertexBuffer9* vertices;
    HRESULT error;
    const char* operation;
    bool check(HRESULT result,const char* name);
#ifdef _XBOX
    bool initialize_shader(IDirect3DDevice9* owner, const char* pixel_program);
    bool copy_filtered(IDirect3DSurface9* target, IDirect3DTexture9* source, bool linear);
#endif
    xrR1TargetReload(const xrR1TargetReload&);
    xrR1TargetReload& operator=(const xrR1TargetReload&);
public:
    xrR1TargetReload();
    ~xrR1TargetReload();
    bool initialize(IDirect3DDevice9* owner);
    bool copy(IDirect3DSurface9* target,IDirect3DTexture9* source);
#ifdef _XBOX
    bool initialize_fxaa(IDirect3DDevice9* owner);
    bool apply_fxaa(IDirect3DSurface9* target, IDirect3DTexture9* source);
#endif
    void shutdown();
    HRESULT last_error()const{return error;}
    const char* last_operation()const{return operation;}
};
