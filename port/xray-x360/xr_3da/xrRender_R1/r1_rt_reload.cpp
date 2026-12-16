#include "../../xrCore/xrCore.h"
#include "r1_rt_reload.h"
#include <d3dx9.h>

#ifdef XR_R1_RELOAD_TEST_FAILURE
// Only the separately labelled failure fixture defines this test hook.
extern bool xrR1ReloadTestFailure();
#endif

#ifdef _XBOX
extern "C" void xr_pressure_create_begin();
extern "C" void xr_pressure_create_end(HRESULT);
#endif
namespace {
template<class T>void release(T*& value){if(value){value->Release();value=NULL;}}
struct copy_vertex{float x,y,z,w,u,v;};
const char* vertex_source="float4 texel:register(c0);struct I{float4 p:POSITION0;float2 uv:TEXCOORD0;};struct O{float4 p:POSITION0;float2 uv:TEXCOORD0;};O main(I i){O o;o.p=i.p;o.uv=i.uv+texel.xy;return o;}";
#ifdef _XBOX
const char* fxaa_source=
    "sampler2D image : register(s0);\n"
    "float4 inverse_size : register(c0);\n"
    "\n"
    "float luma(float3 rgb)\n"
    "{\n"
    "    return dot(rgb, float3(0.299, 0.587, 0.114));\n"
    "}\n"
    "\n"
    "float4 main(float2 uv : TEXCOORD0) : COLOR0\n"
    "{\n"
    "    float2 step = inverse_size.xy;\n"
    "    float4 center = tex2D(image, uv);\n"
    "    float nw = luma(tex2D(image, uv + step * float2(-1, -1)).rgb);\n"
    "    float ne = luma(tex2D(image, uv + step * float2( 1, -1)).rgb);\n"
    "    float sw = luma(tex2D(image, uv + step * float2(-1,  1)).rgb);\n"
    "    float se = luma(tex2D(image, uv + step * float2( 1,  1)).rgb);\n"
    "    float m = luma(center.rgb);\n"
    "    float lo = min(m, min(min(nw, ne), min(sw, se)));\n"
    "    float hi = max(m, max(max(nw, ne), max(sw, se)));\n"
    "    if (hi - lo < max(0.035, hi * 0.125))\n"
    "        return center;\n"
    "\n"
    "    float2 dir = float2((sw + se) - (nw + ne), (nw + sw) - (ne + se));\n"
    "    float reduce = max((nw + ne + sw + se) * (0.25 / 8.0), 1.0 / 128.0);\n"
    "    dir = clamp(dir / (min(abs(dir.x), abs(dir.y)) + reduce), -8.0, 8.0) * step;\n"
    "    float3 a = 0.5 * (tex2D(image, uv - dir / 6.0).rgb +\n"
    "                      tex2D(image, uv + dir / 6.0).rgb);\n"
    "    float3 b = 0.5 * a + 0.25 * (tex2D(image, uv - dir / 2.0).rgb +\n"
    "                                  tex2D(image, uv + dir / 2.0).rgb);\n"
    "    float lb = luma(b);\n"
    "    return float4(lb < lo || lb > hi ? a : b, center.a);\n"
    "}\n"
    "\n";
#endif
const char* pixel_source="sampler2D image:register(s0);float4 main(float2 uv:TEXCOORD0):COLOR0{return tex2D(image,uv);}";
}
xrR1TargetReload::xrR1TargetReload():device(NULL),vertex(NULL),pixel(NULL),declaration(NULL),vertices(NULL),error(S_OK),operation("none"){}
xrR1TargetReload::~xrR1TargetReload(){shutdown();}
bool xrR1TargetReload::check(HRESULT result,const char* name){if(SUCCEEDED(result))return true;if(SUCCEEDED(error)){error=result;operation=name;}return false;}
void xrR1TargetReload::shutdown(){release(vertices);release(declaration);release(pixel);release(vertex);release(device);}
bool xrR1TargetReload::initialize(IDirect3DDevice9* owner)
#ifdef _XBOX
{
    return initialize_shader(owner, pixel_source);
}
bool xrR1TargetReload::initialize_fxaa(IDirect3DDevice9* owner)
{
    return initialize_shader(owner, fxaa_source);
}
bool xrR1TargetReload::initialize_shader(IDirect3DDevice9* owner, const char* pixel_program)
#endif
{
#ifndef _XBOX
    const char* pixel_program = pixel_source;
#endif
    error=S_OK;operation="none";if(!owner||device)return check(E_INVALIDARG,"initialize_owner");
    device=owner;device->AddRef();ID3DXBuffer* code=NULL;ID3DXBuffer* messages=NULL;
    HRESULT hr=D3DXCompileShader(vertex_source,unsigned(strlen(vertex_source)),NULL,NULL,"main","vs_3_0",D3DXSHADER_PACKMATRIX_ROWMAJOR,&code,&messages,NULL);release(messages);
    bool ok=check(hr,"compile_vs")&&code&&check(device->CreateVertexShader((DWORD*)code->GetBufferPointer(),&vertex),"create_vs");release(code);
    if(ok){hr=D3DXCompileShader(pixel_program,unsigned(strlen(pixel_program)),NULL,NULL,"main","ps_3_0",D3DXSHADER_PACKMATRIX_ROWMAJOR,&code,&messages,NULL);release(messages);
        ok=check(hr,"compile_ps")&&code&&check(device->CreatePixelShader((DWORD*)code->GetBufferPointer(),&pixel),"create_ps");release(code);}
    const D3DVERTEXELEMENT9 layout[]={{0,0,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},{0,16,D3DDECLTYPE_FLOAT2,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,0},D3DDECL_END()};
    if(ok)ok=check(device->CreateVertexDeclaration(layout,&declaration),"create_decl")&&check(device->CreateVertexBuffer(4*sizeof(copy_vertex),D3DUSAGE_WRITEONLY,0,D3DPOOL_DEFAULT,&vertices,NULL),"create_vb");
    if(ok){
        const copy_vertex quad[4]={{-1,1,0,1,0,0},{-1,-1,0,1,0,1},{1,1,0,1,1,0},{1,-1,0,1,1,1}};
        void* data=NULL;ok=check(vertices->Lock(0,sizeof(quad),&data,0),"vb_lock");
        if(ok){if(data)memcpy(data,quad,sizeof(quad));else ok=check(E_FAIL,"vb_data");bool unlocked=check(vertices->Unlock(),"vb_unlock");ok=ok&&unlocked;}
    }
    if(!ok)shutdown();return ok;
}
bool xrR1TargetReload::copy(IDirect3DSurface9* target,IDirect3DTexture9* source)
#ifdef _XBOX
{
    return copy_filtered(target, source, false);
}
bool xrR1TargetReload::apply_fxaa(IDirect3DSurface9* target, IDirect3DTexture9* source)
{
    return copy_filtered(target, source, true);
}
bool xrR1TargetReload::copy_filtered(IDirect3DSurface9* target, IDirect3DTexture9* source, bool linear)
#endif
{
#ifndef _XBOX
    const bool linear = false;
#endif
    error=S_OK;operation="none";
    if(!device||!vertex||!pixel||!declaration||!vertices||!target||!source)return check(E_INVALIDARG,"copy_resource");
    D3DSURFACE_DESC td,sd;if(!check(target->GetDesc(&td),"target_desc")||!check(source->GetLevelDesc(0,&sd),"source_desc"))return false;
    if(!td.Width||!td.Height||td.Width!=sd.Width||td.Height!=sd.Height||td.Format!=sd.Format||td.MultiSampleType!=D3DMULTISAMPLE_NONE||
        (td.Format!=D3DFMT_X8R8G8B8&&td.Format!=D3DFMT_A8R8G8B8))return check(E_INVALIDARG,"copy_shape_format");
    IDirect3DSurface9* previousTarget=NULL;IDirect3DSurface9* previousDepth=NULL;IDirect3DStateBlock9* state=NULL;D3DVIEWPORT9 previousViewport;RECT previousScissor;
    bool ok=check(device->GetRenderTarget(0,&previousTarget),"get_target")&&check(device->GetViewport(&previousViewport),"get_viewport")&&check(device->GetScissorRect(&previousScissor),"get_scissor");
    if(ok){HRESULT hr=device->GetDepthStencilSurface(&previousDepth);if(hr!=D3DERR_NOTFOUND)ok=check(hr,"get_depth");}
#ifdef _XBOX
    if(ok) {
        xr_pressure_create_begin();
        const HRESULT result=device->CreateStateBlock(D3DSBT_ALL,&state);
        xr_pressure_create_end(result);
        ok=check(result,"state_create")&&check(state->Capture(),"state_capture");
    }
#else
    if(ok)ok=check(device->CreateStateBlock(D3DSBT_ALL,&state),"state_create")&&check(state->Capture(),"state_capture");
#endif
    if(!ok){release(state);release(previousDepth);release(previousTarget);return false;}
    // D3D9 pixel centers are integral: sample the matching source texel center.
    const float texel[4]={.5f/td.Width,.5f/td.Height,0,0};
    D3DVIEWPORT9 viewport={0,0,td.Width,td.Height,0,1};
    if(ok)ok=check(device->SetDepthStencilSurface(NULL),"unbind_depth")&&check(device->SetRenderTarget(0,target),"bind_target")&&check(device->SetViewport(&viewport),"copy_viewport");
    const D3DRENDERSTATETYPE names[]={D3DRS_ZENABLE,D3DRS_ZWRITEENABLE,D3DRS_STENCILENABLE,D3DRS_ALPHABLENDENABLE,D3DRS_ALPHATESTENABLE,D3DRS_SCISSORTESTENABLE,D3DRS_CULLMODE,D3DRS_COLORWRITEENABLE,D3DRS_FILLMODE,D3DRS_CLIPPLANEENABLE,D3DRS_MULTISAMPLEMASK,D3DRS_WRAP0};
    const DWORD values[]={FALSE,FALSE,FALSE,FALSE,FALSE,FALSE,D3DCULL_NONE,15,D3DFILL_SOLID,0,0xffffffff,0};
    for(unsigned i=0;ok&&i<sizeof(names)/sizeof(names[0]);++i)ok=check(device->SetRenderState(names[i],values[i]),"copy_state");
    const D3DTEXTUREFILTERTYPE filter=linear?D3DTEXF_LINEAR:D3DTEXF_POINT;
    if(ok)ok=check(device->SetSamplerState(0,D3DSAMP_MINFILTER,filter),"min_filter")&&check(device->SetSamplerState(0,D3DSAMP_MAGFILTER,filter),"mag_filter")&&
        check(device->SetSamplerState(0,D3DSAMP_MIPFILTER,D3DTEXF_NONE),"mip_filter")&&check(device->SetSamplerState(0,D3DSAMP_ADDRESSU,D3DTADDRESS_CLAMP),"address_u")&&
        check(device->SetSamplerState(0,D3DSAMP_ADDRESSV,D3DTADDRESS_CLAMP),"address_v")&&check(device->SetSamplerState(0,D3DSAMP_MAXMIPLEVEL,0),"base_mip")&&check(device->SetSamplerState(0,D3DSAMP_MIPMAPLODBIAS,0),"lod_bias");
#ifndef _XBOX
    if(ok)ok=check(device->SetRenderState(D3DRS_FOGENABLE,FALSE),"copy_fog")&&check(device->SetRenderState(D3DRS_SRGBWRITEENABLE,FALSE),"copy_srgb")&&check(device->SetSamplerState(0,D3DSAMP_SRGBTEXTURE,FALSE),"srgb_texture");
#endif
    if(ok)ok=check(device->SetVertexShader(vertex),"bind_vs")&&check(device->SetVertexShaderConstantF(0,texel,1),"copy_texel")&&check(device->SetPixelShader(pixel),"bind_ps")&&check(device->SetVertexDeclaration(declaration),"bind_decl")&&
        check(device->SetStreamSource(0,vertices,0,sizeof(copy_vertex)),"bind_vb")&&check(device->SetTexture(0,source),"bind_texture");
#ifdef _XBOX
    if(ok && linear) {
        const float inverse_size[4]={1.f/td.Width,1.f/td.Height,0,0};
        ok=check(device->SetPixelShaderConstantF(0,inverse_size,1),"fxaa_inverse_size");
    }
#endif
#ifdef XR_R1_RELOAD_TEST_FAILURE
    if(ok&&xrR1ReloadTestFailure())ok=check(E_ABORT,"test_injected_after_bind");
#endif
    if(ok)ok=check(device->DrawPrimitive(D3DPT_TRIANGLESTRIP,0,2),"draw_copy");
    // Restore even if an intermediate API failed. CBackend caches were untouched.
    bool restored=check(state->Apply(),"restore_state");restored=check(device->SetRenderTarget(0,previousTarget),"restore_target")&&restored;
    restored=check(device->SetDepthStencilSurface(previousDepth),"restore_depth")&&restored;restored=check(device->SetViewport(&previousViewport),"restore_viewport")&&restored;
    // SetRenderTarget resets the scissor rectangle after state-block Apply.
    restored=check(device->SetScissorRect(&previousScissor),"restore_scissor")&&restored;
    release(state);release(previousDepth);release(previousTarget);return ok&&restored;
}
