#include "../stdafx.h"
#ifdef _XBOX
#include "r1_screen_xbox.h"

namespace {
    bool finite_value(float value)
    {
        u32 bits;memcpy(&bits,&value,sizeof(bits));
        return (bits & 0x7f800000u) != 0x7f800000u;
    }
    const char vertex_name[] = "xbox_screen_postprocess";
    const char rhw_vertex_name[] = "xbox_screen_rhw";
    // The PC pretransformed stream bypasses the vertex shader. Xenon needs
    // an actual program; positions have already been converted to clip space.
    const char vertex_source[] =
        "struct V { float4 p:POSITION; float4 c:COLOR0; float4 g:COLOR1;"
        "float2 t0:TEXCOORD0;float2 t1:TEXCOORD1;float2 t2:TEXCOORD2; };"
        "V main(V i) { return i; }";
}

bool xr_r1_screen_position_xbox(float x,float y,float z,float rhw,
    unsigned width,unsigned height,float* output)
{
    if(!output || !width || !height || !finite_value(x) || !finite_value(y) ||
        !finite_value(z) || !finite_value(rhw) || rhw<=0) return false;
    const float w=1.f/rhw;
    const float values[4]={(x*(2.f/float(width))-1.f)*w,
        (1.f-y*(2.f/float(height)))*w,z*w,w};
    for(unsigned i=0;i<4;++i)if(!finite_value(values[i]))return false;
    memcpy(output,values,sizeof(values));return true;
}

void xr_r1_screen_declaration_xbox(D3DVERTEXELEMENT9 (&elements)[7])
{
    const D3DVERTEXELEMENT9 layout[7]={
        {0,0,D3DDECLTYPE_FLOAT4,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_POSITION,0},
        {0,16,D3DDECLTYPE_D3DCOLOR,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_COLOR,0},
        {0,20,D3DDECLTYPE_D3DCOLOR,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_COLOR,1},
        {0,24,D3DDECLTYPE_FLOAT2,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,0},
        {0,32,D3DDECLTYPE_FLOAT2,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,1},
        {0,40,D3DDECLTYPE_FLOAT2,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,2},
        D3DDECL_END()
    };
    memcpy(elements,layout,sizeof(layout));
}
LPCSTR xr_r1_screen_vertex_name_xbox(){return vertex_name;}
LPCSTR xr_r1_rhw_screen_vertex_name_xbox(){return rhw_vertex_name;}
bool xr_r1_is_rhw_screen_vertex_xbox(LPCSTR name){return name && !_stricmp(name,rhw_vertex_name);}
bool xr_r1_is_screen_vertex_xbox(LPCSTR name){return name && (!_stricmp(name,vertex_name) || xr_r1_is_rhw_screen_vertex_xbox(name));}
bool xr_r1_is_screen_pass_xbox(LPCSTR vertex,LPCSTR pixel)
{
    return vertex && pixel && !_stricmp(vertex,"null") &&
        (!_stricmp(pixel,"postprocess") || !_stricmp(pixel,"postprocess_d") || !_stricmp(pixel,"yuv2rgb"));
}
HRESULT xr_r1_compile_screen_vertex_xbox(ID3DXBuffer** code,ID3DXBuffer** errors)
{
    if(!code)return E_INVALIDARG;
    *code=NULL;if(errors)*errors=NULL;
    // This owned pass-through program has no uniforms/samplers. No synthetic
    // constant table is needed, and generic resource shader metadata stays strict.
    return D3DXCompileShader(vertex_source,sizeof(vertex_source)-1,NULL,NULL,
        "main","vs_3_0",D3DXSHADER_PACKMATRIX_ROWMAJOR,code,errors,NULL);
}
HRESULT xr_r1_compile_rhw_screen_vertex_xbox(ID3DXBuffer** code,ID3DXBuffer** errors,
    ID3DXConstantTable** constants)
{
    if(!code || !constants)return E_INVALIDARG;
    *code=NULL;*constants=NULL;if(errors)*errors=NULL;
    // PC XYZRHW vertices bypass the programmable vertex stage. Xenos needs
    // their actual viewport/reciprocal-W conversion, not the postprocess
    // pass-through program whose caller already supplied clip positions.
    const char source[]=
        "float4 m_screen_viewport;"
        "struct I {float4 p:POSITION;float2 t:TEXCOORD0;};"
        "struct O {float4 p:POSITION;float2 t:TEXCOORD0;};"
        "O main(I i){O o;float w=1.0/i.p.w;"
        "o.p=float4((i.p.xy*m_screen_viewport.xy+m_screen_viewport.zw)*w,i.p.z*w,w);"
        "o.t=i.t;return o;}";
    return D3DXCompileShader(source,sizeof(source)-1,NULL,NULL,"main","vs_3_0",
        D3DXSHADER_PACKMATRIX_ROWMAJOR,code,errors,constants);
}
#endif
