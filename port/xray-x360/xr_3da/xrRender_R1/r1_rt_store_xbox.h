#pragma once
#include <d3d9.h>
#include "r1_rt_reload.h"

// Explicit lifetime; no static destructor may outlive Core/device. Calls to
// prepare and commit surround the genuine backend target/depth setters.
class xrR1TargetStore
{
    struct entry { IDirect3DSurface9* surface;IDirect3DTexture9* image;bool valid; };
    xr_vector<entry> targets;
    IDirect3DDevice9* device;
    xrR1TargetReload reload;
    IDirect3DSurface9* current;
    IDirect3DSurface9* pending;
    HRESULT error;
    const char* operation;
    bool failed;
    bool check(HRESULT hr,const char* name);
    int find(IDirect3DSurface9* surface)const;
    bool actual(IDirect3DSurface9* surface);
    bool pair_valid(IDirect3DSurface9* surface,IDirect3DTexture9* image);
    xrR1TargetStore(const xrR1TargetStore&);
    xrR1TargetStore& operator=(const xrR1TargetStore&);
public:
    xrR1TargetStore();
    ~xrR1TargetStore();
    bool initialize(IDirect3DDevice9* owner,IDirect3DSurface9* main);
    bool add(IDirect3DSurface9* surface,IDirect3DTexture9* image);
    bool remove(IDirect3DSurface9* surface);
    bool prepare(IDirect3DSurface9* next);
    bool prepare(IDirect3DSurface9* next,bool restoreColor);
    bool commit(IDirect3DSurface9* next);
    void shutdown();
    unsigned count()const{return unsigned(targets.size());}
    HRESULT last_error()const{return error;}
    const char* last_operation()const{return operation;}
};
