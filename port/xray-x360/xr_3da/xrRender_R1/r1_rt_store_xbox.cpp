#include "../../xrCore/xrCore.h"
#include "r1_rt_store_xbox.h"

namespace {template<class T>void drop(T*& p){if(p){p->Release();p=NULL;}}}
xrR1TargetStore::xrR1TargetStore():device(NULL),current(NULL),pending(NULL),error(S_OK),operation("none"),failed(false){}
xrR1TargetStore::~xrR1TargetStore(){shutdown();}
bool xrR1TargetStore::check(HRESULT hr,const char* name){if(SUCCEEDED(hr))return true;if(SUCCEEDED(error)){error=hr;operation=name;}return false;}
int xrR1TargetStore::find(IDirect3DSurface9* surface)const{for(unsigned i=0;i<targets.size();++i)if(targets[i].surface==surface)return int(i);return -1;}
bool xrR1TargetStore::actual(IDirect3DSurface9* surface)
{
    IDirect3DSurface9* bound=NULL;bool ok=check(device->GetRenderTarget(0,&bound),"get_actual");
    if(ok)ok=check(bound==surface?S_OK:E_UNEXPECTED,"actual_target");drop(bound);return ok;
}
bool xrR1TargetStore::pair_valid(IDirect3DSurface9* surface,IDirect3DTexture9* image)
{
    if(!surface||!image)return check(E_INVALIDARG,"pair_resource");D3DSURFACE_DESC a,b;
    if(!check(surface->GetDesc(&a),"surface_desc")||!check(image->GetLevelDesc(0,&b),"image_desc"))return false;
    return check(a.Width&&a.Height&&a.Width==b.Width&&a.Height==b.Height&&a.Format==b.Format&&a.MultiSampleType==D3DMULTISAMPLE_NONE&&(a.Format==D3DFMT_A8R8G8B8||a.Format==D3DFMT_X8R8G8B8)?S_OK:E_INVALIDARG,"pair_shape_format");
}
bool xrR1TargetStore::initialize(IDirect3DDevice9* owner,IDirect3DSurface9* main)
{
    error=S_OK;operation="none";
    if(device||!owner||!main)return check(E_INVALIDARG,"initialize_owner");device=owner;device->AddRef();
    IDirect3DTexture9* image=NULL;D3DSURFACE_DESC desc;bool ok=actual(main)&&check(main->GetDesc(&desc),"main_desc");
    if(ok)ok=check((desc.Format==D3DFMT_X8R8G8B8||desc.Format==D3DFMT_A8R8G8B8)&&desc.MultiSampleType==D3DMULTISAMPLE_NONE?S_OK:E_INVALIDARG,"main_format");
    if(ok)ok=check(device->CreateTexture(desc.Width,desc.Height,1,0,desc.Format,D3DPOOL_DEFAULT,&image,NULL),"main_snapshot");
    if(ok&&!reload.initialize(device))ok=check(reload.last_error(),reload.last_operation());
    if(ok){entry value={main,image,false};main->AddRef();targets.push_back(value);image=NULL;current=main;}
    drop(image);if(!ok)shutdown();return ok;
}
bool xrR1TargetStore::add(IDirect3DSurface9* surface,IDirect3DTexture9* image)
{
    error=S_OK;operation="none";
    if(!device||failed||pending||find(surface)>=0)return check(E_INVALIDARG,"add_state");
    for(unsigned i=0;i<targets.size();++i)if(targets[i].image==image)return check(E_INVALIDARG,"duplicate_image");
    if(!pair_valid(surface,image))return false;
    IDirect3DDevice9* a=NULL;IDirect3DDevice9* b=NULL;bool ok=check(surface->GetDevice(&a),"surface_device")&&check(image->GetDevice(&b),"image_device");
    if(ok)ok=check(a==device&&b==device?S_OK:E_INVALIDARG,"resource_owner");drop(a);drop(b);if(!ok)return false;
    entry value={surface,image,false};surface->AddRef();image->AddRef();targets.push_back(value);return true;
}
bool xrR1TargetStore::remove(IDirect3DSurface9* surface)
{
    error=S_OK;operation="none";int at=find(surface);
    if(!device||failed||pending||at<=0||surface==current)return check(E_INVALIDARG,"remove_state");
    drop(targets[at].image);drop(targets[at].surface);targets.erase(targets.begin()+at);return true;
}
bool xrR1TargetStore::prepare(IDirect3DSurface9* next)
{
    return prepare(next,true);
}
bool xrR1TargetStore::prepare(IDirect3DSurface9* next,bool restoreColor)
{
    error=S_OK;operation="none";
    int from=find(current),to=find(next);
    if(!device||failed||pending||from<0||to<0)return check(E_INVALIDARG,"prepare_state");
    if(!actual(current)){failed=true;return false;}
    if(next==current){pending=next;return true;}
    bool ok=check(device->Resolve(D3DRESOLVE_RENDERTARGET0,NULL,targets[from].image,NULL,0,0,NULL,1.f,0,NULL),"save_previous");
    if(ok)targets[from].valid=true;
    if(ok&&restoreColor&&targets[to].valid){ok=reload.copy(next,targets[to].image);if(!ok)check(reload.last_error(),reload.last_operation());}
    if(!ok){failed=true;return false;}pending=next;return true;
}
bool xrR1TargetStore::commit(IDirect3DSurface9* next)
{
    error=S_OK;operation="none";
    if(!device||failed||!pending||pending!=next)return check(E_INVALIDARG,"commit_state");
    if(!actual(next)){failed=true;return false;}current=next;pending=NULL;return true;
}
void xrR1TargetStore::shutdown()
{
    reload.shutdown();for(unsigned i=0;i<targets.size();++i){drop(targets[i].image);drop(targets[i].surface);}
    xr_vector<entry>().swap(targets);current=NULL;pending=NULL;drop(device);failed=false;
}
