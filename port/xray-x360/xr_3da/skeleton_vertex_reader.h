#pragma once
#include "skeleton_bone_reader.h"
#include "xrRender/ogf_swi_le.h"

namespace XrSkeletonVertices {
using XrSkeletonBones::fail;
struct View {const u8* data;u32 format,count,stride,maximumBone;};
struct Indices {const u8* data;u32 count;};
inline bool quantizable(float value,float scale,float bias=0)
{float v=value*scale+bias;return v>=-2147483648.f&&v<2147483648.f;}
inline bool body(const void* raw,u32 bytes,u32 format,u32 count,u32 bones,View& output,LPCSTR& error)
{
    const u8* p=static_cast<const u8*>(raw);u32 stride=format==0x12071980?60:format==0x240e3300?64:0;
    if(!p||!stride||!count||!bones||bones>64||bytes%stride||count!=bytes/stride)return fail(error,"skin_vertex_extent_or_format");
    u32 maximum=0;
    for(u32 i=0;i<count;++i){
        const u8* v=p+i*stride;u32 a=format==0x12071980?xr_read_le32(v+56):xr_read_le16(v);
        u32 b=format==0x12071980?a:xr_read_le16(v+2);if(a>=bones||b>=bones)return fail(error,"skin_vertex_bone");
        if(a>maximum)maximum=a;if(b>maximum)maximum=b;
        u32 floats=format==0x12071980?14:15,offset=format==0x12071980?0:4;
        if(!XrSkeletonBones::floats(v,stride,offset,floats))return fail(error,"skin_vertex_float");
        for(u32 k=0;k<3;++k)if(!quantizable(XrSkeletonBones::number(v+offset+4*k),32767.f/12.f))return fail(error,"skin_position_quantize");
        u32 uv=format==0x12071980?48:56;
        if(!quantizable(XrSkeletonBones::number(v+uv),32767.f/16.f)||!quantizable(XrSkeletonBones::number(v+uv+4),32767.f/16.f))return fail(error,"skin_uv_quantize");
        if(format==0x240e3300&&!quantizable(XrSkeletonBones::number(v+52),255.f,.5f))return fail(error,"skin_weight_quantize");
    }
    View next={p,format,count,stride,maximum};output=next;error="ok";return true;
}
inline bool vertices(const void* raw,u32 bytes,u32 bones,View& output,LPCSTR& error)
{
    const u8* p=static_cast<const u8*>(raw);if(!p||bytes<8)return fail(error,"skin_vertex_header");
    return body(p+8,bytes-8,xr_read_le32(p),xr_read_le32(p+4),bones,output,error);
}
inline bool indices(const void* raw,u32 bytes,u32 vertices,Indices& output,LPCSTR& error)
{
    const u8* p=static_cast<const u8*>(raw);if(!p||bytes<4||!vertices)return fail(error,"skin_index_header");
    u32 count=xr_read_le32(p);if(!count||count%3||bytes%2||count!=(bytes-4)/2)return fail(error,"skin_index_extent");
    for(u32 i=0;i<count;++i)if(xr_read_le16(p+4+2*i)>=vertices)return fail(error,"skin_index_reference");
    Indices next={p+4,count};output=next;error="ok";return true;
}
template<class Vector>inline void vector3(Vector& v,const u8* p)
{v.set(XrSkeletonBones::number(p),XrSkeletonBones::number(p+4),XrSkeletonBones::number(p+8));}
template<class Vertex>inline bool decode1(const void* raw,u32 bytes,u32 count,u32 bones,xr_vector<Vertex>& output,LPCSTR& error)
{
    View view;if(!body(raw,bytes,0x12071980,count,bones,view,error))return false;xr_vector<Vertex> next;next.resize(count);
    for(u32 i=0;i<count;++i){const u8* p=view.data+i*60;Vertex& v=next[i];
        vector3(v.P,p);vector3(v.N,p+12);vector3(v.T,p+24);vector3(v.B,p+36);v.u=XrSkeletonBones::number(p+48);v.v=XrSkeletonBones::number(p+52);v.matrix=xr_read_le32(p+56);}
    output.swap(next);error="ok";return true;
}
template<class Vertex>inline bool decode2(const void* raw,u32 bytes,u32 count,u32 bones,xr_vector<Vertex>& output,LPCSTR& error)
{
    View view;if(!body(raw,bytes,0x240e3300,count,bones,view,error))return false;xr_vector<Vertex> next;next.resize(count);
    for(u32 i=0;i<count;++i){const u8* p=view.data+i*64;Vertex& v=next[i];v.matrix0=xr_read_le16(p);v.matrix1=xr_read_le16(p+2);
        vector3(v.P,p+4);vector3(v.N,p+16);vector3(v.T,p+28);vector3(v.B,p+40);v.w=XrSkeletonBones::number(p+52);v.u=XrSkeletonBones::number(p+56);v.v=XrSkeletonBones::number(p+60);}
    output.swap(next);error="ok";return true;
}
inline u16 index(const u16* raw,u32 element)
{return xr_read_le16(reinterpret_cast<const u8*>(raw)+2*element);}
inline bool visual(IReader& model,u32 bones,LPCSTR& error)
{
    u32 saved=model.tell();IReader* h=model.open_chunk(1);bool valid=false;View v;Indices ix;
    if(!h){model.seek(saved);return fail(error,"skin_model_header_missing");}
    const u8* header=static_cast<const u8*>(h->pointer());u32 type=h->length()==44?header[1]:0;
    bool headerValid=h->length()==44&&header[0]==4&&(type==4||type==5)&&XrSkeletonBones::floats(header,44,4,10);
    h->close();if(!headerValid){model.seek(saved);return fail(error,"skin_model_header");}
    if(model.find_chunk(21)||model.find_chunk(7)||model.find_chunk(8)){model.seek(saved);return fail(error,"skin_model_container_route");}
    BOOL compressed=FALSE;u32 size=model.find_chunk(3,&compressed);
    if(!size||compressed||!vertices(model.pointer(),size,bones,v,error)){model.seek(saved);return fail(error,"skin_model_vertices");}
    size=model.find_chunk(4,&compressed);
    if(!size||compressed||!indices(model.pointer(),size,v.count,ix,error)){model.seek(saved);return fail(error,"skin_model_indices");}
    if(type==4){IReader* swi=model.open_chunk(6);unsigned count=0;
        valid=swi&&xr_ogf_swi_validate_le(static_cast<const u8*>(swi->pointer()),swi->length(),v.count,ix.count,&count,ix.data,ix.count*2);
        if(swi)swi->close();if(!valid){model.seek(saved);return fail(error,"skin_model_progressive");}}
    size=model.find_chunk(2,&compressed);
    if(size){const u8* bytes=static_cast<const u8*>(model.pointer());u32 at=0;LPCSTR texture,shader;
        if(compressed||!XrSkeletonBones::text(bytes,size,at,texture,256)||!XrSkeletonBones::text(bytes,size,at,shader,256)||at!=size){model.seek(saved);return fail(error,"skin_model_material");}}
    model.seek(saved);error="ok";return true;
}
inline bool parent(IReader& model,LPCSTR& error)
{
    u32 saved=model.tell();IReader* n=model.open_chunk(13);XrSkeletonBones::Names names;
    bool valid=n&&XrSkeletonBones::names(n->pointer(),n->length(),names,error);if(n)n->close();
    if(!valid){model.seek(saved);return fail(error,"skin_parent_bones");}
    IReader* c=model.open_chunk(9);if(!c){model.seek(saved);return fail(error,"skin_parent_children_missing");}
    const u8* data=static_cast<const u8*>(c->pointer());u32 bytes=c->length(),at=0,count=0;
    while(at<bytes){if(bytes-at<8){c->close();model.seek(saved);return fail(error,"skin_child_header");}
        u32 id=xr_read_le32(data+at)&0x7fffffff,size=xr_read_le32(data+at+4);at+=8;
        if(id!=count||size>bytes-at){c->close();model.seek(saved);return fail(error,"skin_child_bounds_or_order");}at+=size;++count;}
    if(!count){c->close();model.seek(saved);return fail(error,"skin_children_empty");}
    for(u32 i=0;i<count;++i){IReader* child=c->open_chunk(i);valid=child&&visual(*child,names.count,error);if(child)child->close();
        if(!valid){c->close();model.seek(saved);return false;}}
    c->close();model.seek(saved);error="ok";return true;
}
}
