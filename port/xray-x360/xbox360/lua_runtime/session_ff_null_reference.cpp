#include <windows.h>
#include <d3dx9.h>
#include <stdio.h>
#include <string.h>
#include "session_ff_null_values.h"

// Original Windows API diagnostic; no engine owner or generated shader.
struct Vertex {float x,y,z,rhw;DWORD diffuse,specular;float u,v;};
static char csv[1048576]={0},result[2048]={0};
static unsigned queries=0;static const unsigned wide=8,high=8;
static IDirect3D9* factory=NULL;static IDirect3DDevice9* device=NULL;
static IDirect3DSurface9* base=NULL,*target=NULL,*readback=NULL;
static IDirect3DTexture9* texture=NULL;static HWND window=NULL;
static bool check(HRESULT hr,const char* operation)
{
    if(SUCCEEDED(hr))return true;char s[256];sprintf_s(s,"ERROR operation=%s result=%08x\n",operation,unsigned(hr));strcat_s(result,s);return false;
}
static bool stage(unsigned i,unsigned op,unsigned a1,unsigned a2,unsigned alpha,unsigned aa1)
{
    return check(device->SetTextureStageState(i,D3DTSS_COLOROP,op),"colorop")&&check(device->SetTextureStageState(i,D3DTSS_COLORARG1,a1),"color1")&&check(device->SetTextureStageState(i,D3DTSS_COLORARG2,a2),"color2")&&check(device->SetTextureStageState(i,D3DTSS_COLORARG0,D3DTA_CURRENT),"color0")&&check(device->SetTextureStageState(i,D3DTSS_ALPHAOP,alpha),"alphaop")&&check(device->SetTextureStageState(i,D3DTSS_ALPHAARG1,aa1),"alpha1")&&check(device->SetTextureStageState(i,D3DTSS_ALPHAARG2,D3DTA_CURRENT),"alpha2");
}
static bool initialize()
{
    window=CreateWindowExA(0,"STATIC","Original NULL texture reference",WS_OVERLAPPEDWINDOW,0,0,128,96,NULL,NULL,GetModuleHandle(NULL),NULL);if(!window)return false;
    factory=Direct3DCreate9(D3D_SDK_VERSION);if(!factory)return false;
    D3DPRESENT_PARAMETERS pp;memset(&pp,0,sizeof(pp));pp.Windowed=TRUE;pp.hDeviceWindow=window;pp.BackBufferWidth=128;pp.BackBufferHeight=96;pp.BackBufferCount=1;pp.SwapEffect=D3DSWAPEFFECT_DISCARD;pp.PresentationInterval=D3DPRESENT_INTERVAL_IMMEDIATE;
    if(!check(factory->CreateDevice(0,D3DDEVTYPE_REF,window,D3DCREATE_SOFTWARE_VERTEXPROCESSING,&pp,&device),"CreateDevice"))return false;
    char path[MAX_PATH]={0};HMODULE reference=GetModuleHandleA("d3dref9.dll");if(reference)GetModuleFileNameA(reference,path,sizeof(path));sprintf_s(result,"REFERENCE type=REF module=%s\n",path[0]?path:"unknown");
    if(!check(device->GetRenderTarget(0,&base),"Base")||!check(device->CreateRenderTarget(wide,high,D3DFMT_A8R8G8B8,D3DMULTISAMPLE_NONE,0,FALSE,&target,NULL),"Target")||!check(device->SetRenderTarget(0,target),"SetTarget")||!check(device->CreateOffscreenPlainSurface(wide,high,D3DFMT_A8R8G8B8,D3DPOOL_SYSTEMMEM,&readback,NULL),"Readback")||!check(device->CreateTexture(1,1,1,0,D3DFMT_A8R8G8B8,D3DPOOL_MANAGED,&texture,NULL),"Texture"))return false;
    D3DLOCKED_RECT lock;if(!check(texture->LockRect(0,&lock,NULL,0),"LockTexture"))return false;*(DWORD*)lock.pBits=ff_null_texel;texture->UnlockRect(0);
    const D3DRENDERSTATETYPE states[]={D3DRS_LIGHTING,D3DRS_DITHERENABLE,D3DRS_SPECULARENABLE,D3DRS_FOGENABLE,D3DRS_ZENABLE,D3DRS_ALPHATESTENABLE,D3DRS_ALPHABLENDENABLE};for(unsigned i=0;i<sizeof(states)/sizeof(states[0]);++i)if(!check(device->SetRenderState(states[i],FALSE),"renderstate"))return false;
    if(!check(device->SetRenderState(D3DRS_CULLMODE,D3DCULL_NONE),"Cull")||!check(device->SetRenderState(D3DRS_TEXTUREFACTOR,ff_null_factor),"Factor")||!check(device->SetRenderState(D3DRS_COLORWRITEENABLE,15),"Mask")||!check(device->SetVertexShader(NULL),"FixedVertex")||!check(device->SetPixelShader(NULL),"FixedPixel")||!check(device->SetFVF(D3DFVF_XYZRHW|D3DFVF_DIFFUSE|D3DFVF_SPECULAR|D3DFVF_TEX1),"FVF"))return false;
    D3DVIEWPORT9 viewport={0,0,wide,high,0,1};return check(device->SetViewport(&viewport),"Viewport");
}
static bool query(unsigned empty,unsigned color,unsigned a1,unsigned a2,unsigned alpha,unsigned aa1)
{
    for(unsigned i=0;i<4;++i){if(!stage(i,D3DTOP_DISABLE,D3DTA_TEXTURE,D3DTA_CURRENT,D3DTOP_DISABLE,D3DTA_TEXTURE)||!check(device->SetTexture(i,i==empty?NULL:texture),"BindTexture"))return false;
        if(!check(device->SetSamplerState(i,D3DSAMP_MINFILTER,D3DTEXF_POINT),"Min")||!check(device->SetSamplerState(i,D3DSAMP_MAGFILTER,D3DTEXF_POINT),"Mag")||!check(device->SetSamplerState(i,D3DSAMP_MIPFILTER,D3DTEXF_NONE),"Mip")||!check(device->SetTextureStageState(i,D3DTSS_TEXCOORDINDEX,0),"UV"))return false;}
    if(empty==1&&!stage(0,D3DTOP_MODULATE,D3DTA_TEXTURE,D3DTA_DIFFUSE,D3DTOP_MODULATE,D3DTA_TEXTURE))return false;
    if(!stage(empty,color,a1,a2,alpha,aa1)||!stage(empty+1,D3DTOP_ADD,D3DTA_CURRENT,D3DTA_TFACTOR,D3DTOP_MODULATE,D3DTA_CURRENT))return false;
    // Sentinel alpha multiplies by factor, unlike the generic candidate ARG2.
    if(!check(device->SetTextureStageState(empty+1,D3DTSS_ALPHAARG2,D3DTA_TFACTOR),"SentinelAlpha"))return false;
    DWORD passes=0;HRESULT validation=device->ValidateDevice(&passes);
    const Vertex vertices[4]={{0,8,.25f,1,ff_null_diffuse,ff_null_specular,.5f,.5f},{0,0,.25f,1,ff_null_diffuse,ff_null_specular,.5f,.5f},{8,8,.25f,1,ff_null_diffuse,ff_null_specular,.5f,.5f},{8,0,.25f,1,ff_null_diffuse,ff_null_specular,.5f,.5f}};
    if(!check(device->Clear(0,NULL,D3DCLEAR_TARGET,0xff010203,1,0),"Clear")||!check(device->BeginScene(),"Begin")||!check(device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP,2,vertices,sizeof(Vertex)),"Draw")||!check(device->EndScene(),"End")||!check(device->GetRenderTargetData(target,readback),"Capture"))return false;
    D3DLOCKED_RECT lock;if(!check(readback->LockRect(&lock,NULL,D3DLOCK_READONLY),"LockCapture"))return false;DWORD color_out=*(DWORD*)lock.pBits;bool uniform=true;
    for(unsigned y=0;y<high;++y)for(unsigned x=0;x<wide;++x)uniform=uniform&&((DWORD*)((BYTE*)lock.pBits+y*lock.Pitch))[x]==color_out;readback->UnlockRect();
    char row[256];sprintf_s(row,"%u,%u,%u,%u,%u,%u,%u,%08x,%08x,%u,%u\n",queries,empty,color,a1,a2,alpha,aa1,color_out,unsigned(validation),unsigned(passes),uniform?1:0);strcat_s(csv,row);++queries;return uniform;
}
template<class T>static void release(T*& p){if(p){p->Release();p=NULL;}}
int main()
{
    strcpy_s(csv,"id,nullstage,colorop,colorarg1,colorarg2,alphaop,alphaarg1,argb,validation,passes,uniform\n");bool good=initialize();
    const unsigned ops[10]={D3DTOP_SELECTARG1,D3DTOP_SELECTARG2,D3DTOP_MODULATE,D3DTOP_MODULATE2X,D3DTOP_MODULATE4X,D3DTOP_ADD,D3DTOP_BLENDDIFFUSEALPHA,D3DTOP_BLENDTEXTUREALPHA,D3DTOP_DOTPRODUCT3,D3DTOP_MULTIPLYADD};
    const unsigned args[4]={D3DTA_TEXTURE,D3DTA_DIFFUSE,D3DTA_CURRENT,D3DTA_TFACTOR};
    for(unsigned empty=0;good&&empty<2;++empty)for(unsigned op=0;good&&op<10;++op)for(unsigned a=0;good&&a<4;++a)for(unsigned b=0;good&&b<4;++b)for(unsigned alpha=0;good&&alpha<2;++alpha)for(unsigned aa=0;good&&aa<4;++aa)good=query(empty,ops[op],args[a],args[b],alpha?D3DTOP_MODULATE:D3DTOP_SELECTARG1,args[aa]);
    const unsigned alpha_ops[9]={D3DTOP_SELECTARG1,D3DTOP_SELECTARG2,D3DTOP_MODULATE,D3DTOP_MODULATE2X,D3DTOP_MODULATE4X,D3DTOP_ADD,D3DTOP_BLENDDIFFUSEALPHA,D3DTOP_BLENDTEXTUREALPHA,D3DTOP_MULTIPLYADD};
    for(unsigned empty=0;good&&empty<2;++empty)for(unsigned op=0;good&&op<9;++op)for(unsigned aa=0;good&&aa<4;++aa)good=query(empty,D3DTOP_SELECTARG1,D3DTA_DIFFUSE,D3DTA_CURRENT,alpha_ops[op],args[aa]);
    if(device){for(unsigned i=0;i<4;++i)device->SetTexture(i,NULL);if(base)device->SetRenderTarget(0,base);}release(texture);release(target);release(readback);release(base);
    ULONG device_refs=device?device->Release():0;device=NULL;ULONG factory_refs=factory?factory->Release():0;factory=NULL;if(window)DestroyWindow(window);
    good=good&&queries==2632&&device_refs==0&&factory_refs==0;char row[256];sprintf_s(row,"NULL_REFERENCE %s queries=%u device=%u factory=%u\n",good?"PASS":"FAIL",queries,unsigned(device_refs),unsigned(factory_refs));strcat_s(result,row);
    FILE* f=fopen("null_texture_queries.csv","wb");bool saved=f&&fwrite(csv,1,strlen(csv),f)==strlen(csv);if(f)saved=fclose(f)==0&&saved;
    f=fopen("session_ff_null_reference.txt","wb");saved=f&&fwrite(result,1,strlen(result),f)==strlen(result)&&saved;if(f)saved=fclose(f)==0&&saved;
    return good&&saved?0:33;
}
