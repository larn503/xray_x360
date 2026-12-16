#include "r1_ff_vertex.h"
#include <stdio.h>
#include <string.h>

namespace {
bool fail(xr_r1_ff_vertex_error* e,unsigned code,unsigned element=0,unsigned field=0,unsigned value=0)
{
    if(e){e->code=code;e->element=element;e->field=field;e->value=value;}return false;
}
unsigned bytes(unsigned type)
{
    switch(type){
    case D3DDECLTYPE_FLOAT1:return 4;
    case D3DDECLTYPE_FLOAT2:return 8;
    case D3DDECLTYPE_FLOAT3:return 12;
    case D3DDECLTYPE_FLOAT4:return 16;
    case D3DDECLTYPE_D3DCOLOR:case D3DDECLTYPE_SHORT2:return 4;
    case D3DDECLTYPE_SHORT4:return 8;
    default:return 0;
    }
}
bool float_type(unsigned type)
{
    return type==D3DDECLTYPE_FLOAT1||type==D3DDECLTYPE_FLOAT2||
        type==D3DDECLTYPE_FLOAT3||type==D3DDECLTYPE_FLOAT4;
}
bool same_element(const D3DVERTEXELEMENT9& a,const D3DVERTEXELEMENT9& b)
{
    // The native Type is wider than the PC byte; struct padding is not state.
    return a.Stream==b.Stream&&a.Offset==b.Offset&&a.Type==b.Type&&
        a.Method==b.Method&&a.Usage==b.Usage&&a.UsageIndex==b.UsageIndex;
}
void copy_element(D3DVERTEXELEMENT9& a,const D3DVERTEXELEMENT9& b)
{
    a.Stream=b.Stream;a.Offset=b.Offset;a.Type=b.Type;
    a.Method=b.Method;a.Usage=b.Usage;a.UsageIndex=b.UsageIndex;
}
struct writer {
    char data[8192];unsigned length;bool good;
    writer():length(0),good(true){data[0]=0;}
    void add(const char* text){size_t n=strlen(text);if(n>=sizeof(data)-length){good=false;return;}memcpy(data+length,text,n+1);length+=unsigned(n);}
};
}

bool xr_r1_ff_layout_declaration(unsigned layout,D3DVERTEXELEMENT9* elements,
    unsigned capacity,unsigned* count,unsigned* stride)
{
    if(!elements||!count||!stride||layout>xr_r1_ff_lit)return false;
    const unsigned uv_count[5]={0,1,2,4,1};const bool object=layout==xr_r1_ff_lit;
    const unsigned pbytes=object?12:16,n=uv_count[layout]+3;
    if(capacity<n)return false;
    D3DVERTEXELEMENT9 values[7];memset(values,0,sizeof(values));
    values[0].Stream=0;values[0].Offset=0;
    if(object)values[0].Type=D3DDECLTYPE_FLOAT3;else values[0].Type=D3DDECLTYPE_FLOAT4;
    values[0].Method=D3DDECLMETHOD_DEFAULT;values[0].Usage=D3DDECLUSAGE_POSITION;values[0].UsageIndex=0;
    const D3DVERTEXELEMENT9 color={0,WORD(pbytes),D3DDECLTYPE_D3DCOLOR,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_COLOR,0};copy_element(values[1],color);
    for(unsigned i=0;i<uv_count[layout];++i){
        const D3DVERTEXELEMENT9 uv={0,WORD(pbytes+4+i*8),D3DDECLTYPE_FLOAT2,D3DDECLMETHOD_DEFAULT,D3DDECLUSAGE_TEXCOORD,BYTE(i)};copy_element(values[i+2],uv);
    }
    const D3DVERTEXELEMENT9 end=D3DDECL_END();copy_element(values[n-1],end);
    memcpy(elements,values,n*sizeof(values[0]));*count=n;*stride=pbytes+4+uv_count[layout]*8;return true;
}

bool xr_r1_ff_vertex_inspect(const D3DVERTEXELEMENT9* elements,unsigned count,
    unsigned stride,unsigned coordinates,xr_r1_ff_vertex* output,xr_r1_ff_vertex_error* e)
{
    if(!elements||!output)return fail(e,xr_r1_ff_vertex_error::null_argument);
    if(count<2||count>65)return fail(e,xr_r1_ff_vertex_error::bad_count,0,0,count);
    if(coordinates>xr_r1_ff_vertex::clip_position)return fail(e,xr_r1_ff_vertex_error::bad_coordinates,0,0,coordinates);
    xr_r1_ff_vertex result={coordinates,0,0,0};
    const D3DVERTEXELEMENT9 end=D3DDECL_END();
    if(!same_element(elements[count-1],end))return fail(e,xr_r1_ff_vertex_error::bad_end,count-1);
    for(unsigned i=0;i<count-1;++i){
        const D3DVERTEXELEMENT9& a=elements[i];
        if(a.Stream!=0)return fail(e,xr_r1_ff_vertex_error::bad_stream,i,0,a.Stream);
        if(a.Method!=D3DDECLMETHOD_DEFAULT)return fail(e,xr_r1_ff_vertex_error::bad_method,i,0,a.Method);
        const unsigned size=bytes(a.Type);
        if(!size)return fail(e,xr_r1_ff_vertex_error::bad_type,i,0,a.Type);
        if(a.Offset>stride||size>stride-a.Offset)return fail(e,xr_r1_ff_vertex_error::bad_extent,i,a.Offset,stride);
        for(unsigned j=0;j<i;++j)if(a.Usage==elements[j].Usage&&a.UsageIndex==elements[j].UsageIndex)
            return fail(e,xr_r1_ff_vertex_error::duplicate_semantic,i,a.Usage,a.UsageIndex);
        switch(a.Usage){
        case D3DDECLUSAGE_POSITION:
            if(a.UsageIndex||!(a.Type==D3DDECLTYPE_FLOAT3||a.Type==D3DDECLTYPE_FLOAT4))return fail(e,xr_r1_ff_vertex_error::bad_position,i);
            result.position_components=a.Type==D3DDECLTYPE_FLOAT3?3:4;break;
        case D3DDECLUSAGE_COLOR:
            if(a.UsageIndex>1||!(a.Type==D3DDECLTYPE_D3DCOLOR||a.Type==D3DDECLTYPE_FLOAT4))return fail(e,xr_r1_ff_vertex_error::bad_usage,i,a.Usage,a.UsageIndex);
            result.color_mask|=1<<a.UsageIndex;break;
        case D3DDECLUSAGE_TEXCOORD:
            if(a.UsageIndex>=8||!(float_type(a.Type)||a.Type==D3DDECLTYPE_SHORT2||a.Type==D3DDECLTYPE_SHORT4))return fail(e,xr_r1_ff_vertex_error::bad_usage,i,a.Usage,a.UsageIndex);
            result.texcoord_mask|=1<<a.UsageIndex;break;
        case D3DDECLUSAGE_NORMAL:case D3DDECLUSAGE_TANGENT:case D3DDECLUSAGE_BINORMAL:
            // Present but not read by an explicitly unlit program.
            if(a.UsageIndex)return fail(e,xr_r1_ff_vertex_error::bad_usage,i,a.Usage,a.UsageIndex);break;
        default:return fail(e,xr_r1_ff_vertex_error::bad_usage,i,a.Usage,a.UsageIndex);
        }
    }
    if(!result.position_components||(coordinates!=xr_r1_ff_vertex::object_position&&result.position_components!=4))return fail(e,xr_r1_ff_vertex_error::bad_position);
    *output=result;if(e)memset(e,0,sizeof(*e));return true;
}

bool xr_r1_ff_vertex_source(const xr_r1_ff_vertex* v,const xr_r1_ff_pixel* p,
    char* output,unsigned capacity,xr_r1_ff_vertex_error* e)
{
    if(!v||!p||!output)return fail(e,xr_r1_ff_vertex_error::null_argument);
    if(v->coordinates>xr_r1_ff_vertex::clip_position)return fail(e,xr_r1_ff_vertex_error::bad_coordinates,0,0,v->coordinates);
    if((v->position_components!=3&&v->position_components!=4)||
        (v->coordinates!=xr_r1_ff_vertex::object_position&&v->position_components!=4))return fail(e,xr_r1_ff_vertex_error::bad_position);
    if(v->color_mask&~3u||v->texcoord_mask&~255u)return fail(e,xr_r1_ff_vertex_error::bad_usage);
    xr_r1_ff_usage use;xr_r1_ff_error pe;
    if(!xr_r1_ff_pixel_validate(p,&use,&pe))return fail(e,xr_r1_ff_vertex_error::bad_pixel,pe.stage,pe.field,pe.value);
    unsigned input_uv=0;
    for(unsigned i=0;i<use.stages;++i){
        if(!(use.texture_mask&(1<<i)))continue;
        if(p->stages[i].texcoord_index>=8)return fail(e,xr_r1_ff_vertex_error::bad_texcoord,i,0,p->stages[i].texcoord_index);
        if(p->stages[i].transform_flags!=D3DTTFF_DISABLE)return fail(e,xr_r1_ff_vertex_error::bad_transform,i,0,p->stages[i].transform_flags);
        input_uv|=1<<p->stages[i].texcoord_index;
    }
    input_uv&=v->texcoord_mask;
    writer w;char row[512];
    if(v->coordinates==xr_r1_ff_vertex::object_position)w.add("float4x4 m_WVP;\n");
    if(v->coordinates==xr_r1_ff_vertex::screen_rhw)w.add("float4 ff_viewport;\n"); // width,height,x,y of actual viewport
    w.add("struct V{float4 p:POSITION;");
    if(v->color_mask&1)w.add("float4 d:COLOR0;");if(v->color_mask&2)w.add("float4 s:COLOR1;");
    for(unsigned i=0;i<8;++i)if(input_uv&(1<<i)){sprintf_s(row,"float4 uv%u:TEXCOORD%u;",i,i);w.add(row);}
    w.add("};struct O{float4 p:POSITION;float4 d:COLOR0;float4 s:COLOR1;");
    for(unsigned i=0;i<8;++i){sprintf_s(row,"float4 uv%u:TEXCOORD%u;",i,i);w.add(row);}
    w.add("};O main(V i){O o;\n");
    if(v->coordinates==xr_r1_ff_vertex::object_position)w.add("o.p=mul(m_WVP,i.p);\n");
    else if(v->coordinates==xr_r1_ff_vertex::clip_position)w.add("o.p=i.p;\n");
    else w.add("float w=1.0/i.p.w;o.p=float4(((i.p.x-ff_viewport.z)*2.0/ff_viewport.x-1.0)*w,(1.0-(i.p.y-ff_viewport.w)*2.0/ff_viewport.y)*w,i.p.z*w,w);\n");
    w.add(v->color_mask&1?"o.d=i.d;":"o.d=float4(1,1,1,1);");
    w.add(v->color_mask&2?"o.s=i.s;":"o.s=float4(0,0,0,0);");
    for(unsigned i=0;i<8;++i){
        if(i<use.stages&&(use.texture_mask&(1<<i))&&(input_uv&(1<<p->stages[i].texcoord_index)))sprintf_s(row,"o.uv%u=i.uv%u;",i,p->stages[i].texcoord_index);
        else sprintf_s(row,"o.uv%u=float4(0,0,0,1);",i);
        w.add(row);
    }
    w.add("return o;}\n");
    if(!w.good||capacity<=w.length)return fail(e,xr_r1_ff_vertex_error::small_buffer,0,0,w.length+1);
    memcpy(output,w.data,w.length+1);if(e)memset(e,0,sizeof(*e));return true;
}

HRESULT xr_r1_ff_vertex_compile(const xr_r1_ff_vertex* v,const xr_r1_ff_pixel* p,
    ID3DXBuffer** code,ID3DXBuffer** errors,ID3DXConstantTable** constants,xr_r1_ff_vertex_error* e)
{
    if(!code){fail(e,xr_r1_ff_vertex_error::null_argument);return E_INVALIDARG;}
    *code=NULL;if(errors)*errors=NULL;if(constants)*constants=NULL;
    char source[8192];if(!xr_r1_ff_vertex_source(v,p,source,sizeof(source),e))return E_INVALIDARG;
    return D3DXCompileShader(source,unsigned(strlen(source)),NULL,NULL,"main","vs_3_0",
        D3DXSHADER_PACKMATRIX_ROWMAJOR,code,errors,constants);
}
