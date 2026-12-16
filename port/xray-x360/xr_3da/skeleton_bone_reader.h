#pragma once
#include "../xrCore/xrCore.h"
#include "../xrCore/xr_le_reader.h"

namespace XrSkeletonBones {
inline bool fail(LPCSTR& e,LPCSTR why){e=why;return false;}
inline float number(const u8* p){u32 bits=xr_read_le32(p);float v;memcpy(&v,&bits,4);return v;}
inline bool finite(const u8* p){return (xr_read_le32(p)&0x7f800000)!=0x7f800000;}
// Original assets can carry this opaque word in the unused serialized
// friction field. PHShell uses its original constant0.f instead of that field.
inline bool friction_word(const u8* p){return finite(p)||xr_read_le32(p)==0xffffffffu||xr_read_le32(p)==0xff800000u;}
inline void copy_friction(float& destination,const float& source){memcpy(&destination,&source,sizeof(float));}
inline bool floats(const u8* p,u32 bytes,u32 at,u32 count)
{if(at>bytes||count>(bytes-at)/4)return false;for(u32 i=0;i<count;++i)if(!finite(p+at+4*i))return false;return true;}
inline bool text(const u8* p,u32 bytes,u32& at,LPCSTR& value,u32 maxBytes=0xffffffff)
{
    if(at>=bytes)return false;u32 start=at;
    while(at<bytes&&p[at])++at;
    if(at==bytes||at-start>=maxBytes)return false;
    value=reinterpret_cast<LPCSTR>(p+start);++at;return true;
}
inline u8 lower(u8 c){return c>='A'&&c<='Z'?u8(c+('a'-'A')):c;}
inline bool same(LPCSTR a,LPCSTR b)
{while(*a&&*b){if(lower(u8(*a))!=lower(u8(*b)))return false;++a;++b;}return *a==*b;}
struct Name { LPCSTR name,parent;const u8* box; };
struct Names {u32 count,root;Name records[63];};
inline bool names(const void* raw,u32 bytes,Names& output,LPCSTR& error)
{
    const u8* p=static_cast<const u8*>(raw);if(!p||bytes<4)return fail(error,"bone_names_header");
    Names next;ZeroMemory(&next,sizeof(next));next.count=xr_read_le32(p);
    if(!next.count||next.count>=64||next.count>(bytes-4)/62)return fail(error,"bone_names_count");
    u32 at=4;
    for(u32 i=0;i<next.count;++i){
        Name& r=next.records[i];
        if(!text(p,bytes,at,r.name,256)||!*r.name||!text(p,bytes,at,r.parent,256))return fail(error,"bone_names_string");
        if(!floats(p,bytes,at,15))return fail(error,"bone_names_box");r.box=p+at;at+=60;
        for(u32 j=0;j<i;++j)if(same(r.name,next.records[j].name))return fail(error,"bone_names_duplicate");
    }
    if(at!=bytes)return fail(error,"bone_names_trailing");
    u32 parents[63],roots=0;
    for(u32 i=0;i<next.count;++i){
        parents[i]=0xffffffff;
        if(!*next.records[i].parent){next.root=i;++roots;continue;}
        for(u32 j=0;j<next.count;++j)if(same(next.records[i].parent,next.records[j].name)){parents[i]=j;break;}
        if(parents[i]==0xffffffff)return fail(error,"bone_names_parent");
    }
    if(roots!=1)return fail(error,"bone_names_root");
    for(u32 i=0;i<next.count;++i){u32 node=i,steps=0;while(node!=0xffffffff){if(++steps>next.count)return fail(error,"bone_names_cycle");node=parents[node];}}
    output=next;error="ok";return true;
}
struct Ik {
    LPCSTR material;u32 version,jointType,ikFlags;u16 shapeType,shapeFlags;
    float shape[27],limits[12],spring,damping,force,torque,friction;
    float rotation[3],translation[3],mass,center[3];
};
inline bool ik_record(const void* raw,u32 bytes,u32& position,Ik& output,LPCSTR& error)
{
    const u8* p=static_cast<const u8*>(raw);u32 at=position;
    if(!p||at>bytes||bytes-at<4)return fail(error,"bone_ik_header");
    Ik next;ZeroMemory(&next,sizeof(next));next.version=xr_read_le32(p+at);at+=4;
    if(next.version!=1)return fail(error,"bone_ik_version");
    if(!text(p,bytes,at,next.material)||!*next.material)return fail(error,"bone_ik_material");
    if(bytes-at<112)return fail(error,"bone_ik_shape_bounds");
    next.shapeType=xr_read_le16(p+at);next.shapeFlags=xr_read_le16(p+at+2);
    if(next.shapeType>3||!floats(p,bytes,at+4,27))return fail(error,"bone_ik_shape");
    for(u32 i=0;i<27;++i)next.shape[i]=number(p+at+4+4*i);at+=112;
    if(bytes-at<76+40)return fail(error,"bone_ik_joint_bounds");
    next.jointType=xr_read_le32(p+at);at+=4;
    if(next.jointType>5||!floats(p,bytes,at,14)||!floats(p,bytes,at+60,2)||!friction_word(p+at+68)||!floats(p,bytes,at+72,10))return fail(error,"bone_ik_joint");
    for(u32 i=0;i<12;++i)next.limits[i]=number(p+at+4*i);at+=48;
    next.spring=number(p+at);next.damping=number(p+at+4);next.ikFlags=xr_read_le32(p+at+8);
    next.force=number(p+at+12);next.torque=number(p+at+16);
    const u32 friction_bits=xr_read_le32(p+at+20);memcpy(&next.friction,&friction_bits,sizeof(friction_bits));at+=24;
    for(u32 i=0;i<3;++i){next.rotation[i]=number(p+at+4*i);next.translation[i]=number(p+at+12+4*i);next.center[i]=number(p+at+28+4*i);}
    next.mass=number(p+at+24);at+=40;
    output=next;position=at;error="ok";return true;
}
inline bool ik_table(const void* raw,u32 bytes,u32 count,LPCSTR& error)
{
    if(!count||count>=64)return fail(error,"bone_ik_count");
    u32 position=0;Ik value;
    for(u32 i=0;i<count;++i)if(!ik_record(raw,bytes,position,value,error))return false;
    if(position!=bytes)return fail(error,"bone_ik_trailing");error="ok";return true;
}
template<class Obb> inline void set_obb(Obb& out,const float* f)
{
    out.m_rotate.i.set(f[0],f[1],f[2]);out.m_rotate.j.set(f[3],f[4],f[5]);out.m_rotate.k.set(f[6],f[7],f[8]);
    out.m_translate.set(f[9],f[10],f[11]);out.m_halfsize.set(f[12],f[13],f[14]);
}
template<class Obb> inline void read_obb(Obb& out,const u8* p)
{float f[15];for(u32 i=0;i<15;++i)f[i]=number(p+4*i);set_obb(out,f);}
inline bool preflight(IReader& model,u32 nameChunk,u32 ikChunk,LPCSTR& error)
{
    const u32 saved=model.tell();IReader* n=model.open_chunk(nameChunk);
    if(!n){model.seek(saved);return fail(error,"bone_names_missing");}
    Names checked;const bool valid=names(n->pointer(),n->length(),checked,error);n->close();
    if(!valid){model.seek(saved);return false;}
    IReader* k=model.open_chunk(ikChunk);bool ikValid=true;
    if(k){ikValid=ik_table(k->pointer(),k->length(),checked.count,error);k->close();}
    model.seek(saved);return ikValid;
}
}
