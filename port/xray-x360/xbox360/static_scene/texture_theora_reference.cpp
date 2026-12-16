#include "../../xrCore/stdafx.h"
#include <d3d9.h>
#include <d3dx9.h>
#include <stdarg.h>
namespace {
const unsigned width=1280,height=720;
char trace[32768];unsigned used=0,checks=0,failures=0,captures=0;bool overflow=false;
struct movie {char name[256];unsigned index,w,h,n,d,duration;} movies[3];
struct vertex {float x,y,z,rhw;DWORD color;float u,v;};
void record(const char* format,...){if(overflow)return;va_list a;va_start(a,format);const int n=_vsnprintf(trace+used,sizeof(trace)-used,format,a);va_end(a);if(n<0||unsigned(n)>=sizeof(trace)-used){overflow=true;return;}used+=unsigned(n);}
void check(bool ok,const char* label){++checks;if(!ok)++failures;record("CHECK %s index=%u name=%s\n",ok?"PASS":"FAIL",checks,label);}
void core_log(LPCSTR text){record("CORE %s\n",text);}
void le32(u8* p,u32 n){for(unsigned i=0;i<4;++i)p[i]=u8(n>>(8*i));}
template<class T>void release(T*& p){if(p){p->Release();p=NULL;}}
bool capture(IDirect3DDevice9* device,IDirect3DSurface9* target,IDirect3DSurface9* system,unsigned cycle,unsigned movie,unsigned phase){
    if(FAILED(device->GetRenderTargetData(target,system)))return false;D3DLOCKED_RECT locked;ZeroMemory(&locked,sizeof(locked));if(FAILED(system->LockRect(&locked,NULL,D3DLOCK_READONLY)))return false;
    char name[160];sprintf_s(name,sizeof(name),"captures/c%u_m%u_p%02u.bmp",cycle,movie,phase);FILE* file=fopen(name,"wb");bool ok=file!=NULL;
    u8 header[54];ZeroMemory(header,sizeof(header));header[0]='B';header[1]='M';le32(header+2,54+width*height*4);le32(header+10,54);le32(header+14,40);le32(header+18,width);le32(header+22,0u-height);header[26]=1;header[28]=32;le32(header+34,width*height*4);
    if(ok)ok=fwrite(header,1,54,file)==54;for(unsigned y=0;y<height&&ok;++y)ok=fwrite(static_cast<const u8*>(locked.pBits)+y*locked.Pitch,1,width*4,file)==width*4;
    if(file&&fclose(file))ok=false;system->UnlockRect();if(ok)++captures;record("CAPTURE cycle=%u movie=%u phase=%u saved=%u\n",cycle,movie,phase,unsigned(ok));return ok;
}
bool draw(IDirect3DDevice9* d,IDirect3DTexture9* t,IDirect3DPixelShader9* ps,unsigned which,unsigned phase){
    const movie& m=movies[which];D3DSURFACE_DESC desc;t->GetLevelDesc(0,&desc);const float u=float(m.w)/desc.Width,v=float(m.h)/desc.Height;
    vertex q[4]={{31.5f,31.5f,.5f,1,0xffffffffu,0,0},{31.5f+m.w,31.5f,.5f,1,0xffffffffu,u,0},{31.5f,31.5f+m.h,.5f,1,0xffffffffu,0,v},{31.5f+m.w,31.5f+m.h,.5f,1,0xffffffffu,u,v}};
    if(FAILED(d->Clear(0,NULL,D3DCLEAR_TARGET|D3DCLEAR_ZBUFFER,phase&1?0xff905020u:0xff234567u,0,0)))return false;
    if(FAILED(d->BeginScene()))return false;bool ok=SUCCEEDED(d->SetTexture(0,t))&&SUCCEEDED(d->SetPixelShader(ps))&&SUCCEEDED(d->SetVertexShader(NULL))&&SUCCEEDED(d->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_TEX1));
    ok=ok&&SUCCEEDED(d->SetRenderState(D3DRS_ZENABLE,FALSE))&&SUCCEEDED(d->SetRenderState(D3DRS_ZWRITEENABLE,FALSE))&&SUCCEEDED(d->SetRenderState(D3DRS_ALPHABLENDENABLE,TRUE))&&SUCCEEDED(d->SetRenderState(D3DRS_SRCBLEND,D3DBLEND_SRCALPHA))&&SUCCEEDED(d->SetRenderState(D3DRS_DESTBLEND,D3DBLEND_INVSRCALPHA))&&SUCCEEDED(d->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE))&&SUCCEEDED(d->SetRenderState(D3DRS_FOGENABLE,FALSE));
    ok=ok&&SUCCEEDED(d->SetSamplerState(0,D3DSAMP_MINFILTER,D3DTEXF_LINEAR))&&SUCCEEDED(d->SetSamplerState(0,D3DSAMP_MAGFILTER,D3DTEXF_LINEAR))&&SUCCEEDED(d->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_LINEAR))&&SUCCEEDED(d->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_WRAP))&&SUCCEEDED(d->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_WRAP));
    ok=ok&&SUCCEEDED(d->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,q,sizeof(vertex)));const HRESULT ended=d->EndScene();return ok&&SUCCEEDED(ended);
}
}
int main(){
    char dll_path[MAX_PATH]={0};FILE* driver=fopen("reference_dll.txt","rb");if(!driver)return 6;
    if(!fgets(dll_path,sizeof(dll_path),driver)){fclose(driver);return 6;}fclose(driver);dll_path[strcspn(dll_path,"\r\n")]=0;
    HMODULE reference_driver=LoadLibraryExA(dll_path,NULL,LOAD_WITH_ALTERED_SEARCH_PATH);
    record("REFERENCE_DRIVER path=%s loaded=%u error=%u\n",dll_path,unsigned(reference_driver!=NULL),GetLastError());
    FILE* input=fopen("movie_cases.txt","rb");if(!input)return 2;for(unsigned i=0;i<3;++i){movie& m=movies[i];if(fscanf(input,"%255s %u %u %u %u %u %u",m.name,&m.index,&m.w,&m.h,&m.n,&m.d,&m.duration)!=7){fclose(input);return 2;}}fclose(input);
    for(unsigned cycle=0;cycle<2;++cycle){
        Core._initialize("texture_theora_ref",core_log,TRUE,"runtime_fs_windows.ltx");check(xr_FS&&xr_EFS&&LogFile,"Core_ready");
        HWND window=CreateWindowExA(0,"STATIC","Movie REF",WS_OVERLAPPEDWINDOW,0,0,1280,720,NULL,NULL,GetModuleHandle(NULL),NULL);
        IDirect3D9* factory=Direct3DCreate9(D3D_SDK_VERSION);IDirect3DDevice9* d=NULL;IDirect3DSurface9* target=NULL,*system=NULL;IDirect3DPixelShader9* shader=NULL;
        D3DPRESENT_PARAMETERS pp;ZeroMemory(&pp,sizeof(pp));pp.Windowed=TRUE;pp.hDeviceWindow=window;pp.BackBufferWidth=width;pp.BackBufferHeight=height;pp.BackBufferFormat=D3DFMT_UNKNOWN;pp.BackBufferCount=1;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;pp.EnableAutoDepthStencil=TRUE;pp.AutoDepthStencilFormat=D3DFMT_D24S8;
        D3DDISPLAYMODE mode;ZeroMemory(&mode,sizeof(mode));D3DCAPS9 caps;ZeroMemory(&caps,sizeof(caps));
        HRESULT display_status=factory?factory->GetAdapterDisplayMode(0,&mode):E_FAIL;HRESULT caps_status=factory?factory->GetDeviceCaps(0,D3DDEVTYPE_REF,&caps):E_FAIL;
        record("REF_CAPS cycle=%u display=%08x format=%u caps=%08x vs=%08x ps=%08x\n",cycle,u32(display_status),u32(mode.Format),u32(caps_status),caps.VertexShaderVersion,caps.PixelShaderVersion);
        const HRESULT create_status=window&&factory?factory->CreateDevice(0,D3DDEVTYPE_REF,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&d):E_FAIL;record("CREATE_REF cycle=%u window=%u factory=%u status=%08x last_error=%u\n",cycle,unsigned(window!=NULL),unsigned(factory!=NULL),u32(create_status),GetLastError());const bool created=SUCCEEDED(create_status);check(created,"actual_D3D9_REF");
        if(created){char module[MAX_PATH]={0};HMODULE ref=GetModuleHandleA("d3dref9.dll");if(ref)GetModuleFileNameA(ref,module,sizeof(module));record("REFERENCE cycle=%u type=REF module=%s\n",cycle,module);
            bool surfaces=SUCCEEDED(d->GetRenderTarget(0,&target))&&SUCCEEDED(d->CreateOffscreenPlainSurface(width,height,D3DFMT_X8R8G8B8,D3DPOOL_SYSTEMMEM,&system,NULL));check(surfaces,"reference_readback");
            ID3DXBuffer* code=NULL,*errors=NULL;const HRESULT compiled=D3DXCompileShaderFromFileA("shaders/r1/yuv2rgb.ps",NULL,NULL,"main_ps_2_0","ps_2_0",D3DXSHADER_PACKMATRIX_ROWMAJOR,&code,&errors,NULL);
            if(errors)record("SHADER_LOG %s\n",static_cast<const char*>(errors->GetBufferPointer()));bool program=SUCCEEDED(compiled)&&code&&SUCCEEDED(d->CreatePixelShader(static_cast<const DWORD*>(code->GetBufferPointer()),&shader));check(program,"unchanged_original_shader");release(code);release(errors);
            if(surfaces&&program)for(unsigned movie=0;movie<3;++movie){IDirect3DTexture9* frames[3]={NULL,NULL,NULL};bool loaded=true;for(unsigned frame=0;frame<3;++frame){char name[100];sprintf_s(name,sizeof(name),"reference/m%u_f%u.dds",movie,frame);loaded=SUCCEEDED(D3DXCreateTextureFromFileExA(d,name,D3DX_DEFAULT,D3DX_DEFAULT,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,D3DX_FILTER_NONE,D3DX_FILTER_NONE,0,NULL,NULL,&frames[frame]))&&loaded;}check(loaded,"independent_reference_textures");
                const unsigned expected[12]={0,0,1,0,1,1,1,2,2,0,2,0};if(loaded)for(unsigned phase=0;phase<12;++phase)check(draw(d,frames[expected[phase]],shader,movie,phase)&&capture(d,target,system,cycle,movie,phase),"reference_image");for(unsigned frame=0;frame<3;++frame)release(frames[frame]);}
            d->SetTexture(0,NULL);d->SetPixelShader(NULL);}
        release(shader);release(system);release(target);ULONG device_refs=0,factory_refs=0;if(d){device_refs=d->Release();d=NULL;}if(factory){factory_refs=factory->Release();factory=NULL;}if(window)DestroyWindow(window);record("RELEASE cycle=%u device=%u factory=%u\n",cycle,unsigned(device_refs),unsigned(factory_refs));check(!device_refs&&!factory_refs,"reference_graphics_cleanup");
        Core._destroy();check(!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer,"Core_cleanup");
    }
    const int result=failures||overflow||checks!=90||captures!=72?3:0;record("TEXTURE_THEORA_REFERENCE_RESULT checks=%u failures=%u cycles=2 captures=%u overflow=%u main_return=%d\n",checks,failures,captures,unsigned(overflow),result);
    FILE* file=fopen("texture_theora_reference.txt","wb");if(!file)return 4;const bool ok=fwrite(trace,1,used,file)==used;if(fclose(file)||!ok)return 5;return result;
}
