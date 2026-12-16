#pragma once
#include "skeleton_bone_reader.h"

namespace XrSkeletonMotions {
using XrSkeletonBones::fail;
using XrSkeletonBones::text;
using XrSkeletonBones::same;
inline u16 read16(IReader& r){const u8* p=static_cast<const u8*>(r.pointer());u16 v=xr_read_le16(p);r.advance(2);return v;}
inline u32 read32(IReader& r){const u8* p=static_cast<const u8*>(r.pointer());u32 v=xr_read_le32(p);r.advance(4);return v;}
inline float read_float(IReader& r){float v=XrSkeletonBones::number(static_cast<const u8*>(r.pointer()));r.advance(4);return v;}
inline void read_vector(IReader& r,Fvector& v){v.x=read_float(r);v.y=read_float(r);v.z=read_float(r);}

struct Definition {LPCSTR name;u32 flags;u16 target,motion;};
struct Params {u32 bones,parts;u16 remap[63];xr_vector<Definition> definitions;};
struct NameLess {bool operator()(LPCSTR a,LPCSTR b)const{
    while(*a&&*b){u8 x=XrSkeletonBones::lower(u8(*a)),y=XrSkeletonBones::lower(u8(*b));if(x!=y)return x<y;++a;++b;}return u8(*a)<u8(*b);
}};
inline bool params(const void* raw,u32 bytes,LPCSTR const* boneNames,u32 boneCount,Params& output,LPCSTR& error)
{
    const u8* p=static_cast<const u8*>(raw);
    if(!p||!boneNames||!boneCount||boneCount>=64||bytes<4)return fail(error,"motion_params_header");
    if(xr_read_le16(p)!=3)return fail(error,"motion_params_version");
    Params next;next.bones=boneCount;next.parts=xr_read_le16(p+2);
    for(u32 i=0;i<63;++i)next.remap[i]=0xffff;
    if(!next.parts||next.parts>4)return fail(error,"motion_params_parts");
    for(u32 i=0;i<boneCount;++i){if(!boneNames[i]||!*boneNames[i])return fail(error,"motion_model_bone_name");next.remap[i]=0xffff;}
    bool used[63]={false};u32 at=4,total=0;LPCSTR partNames[4];
    for(u32 part=0;part<next.parts;++part){
        if(!text(p,bytes,at,partNames[part],128)||!*partNames[part]||bytes-at<2)return fail(error,"motion_partition_name");
        for(u32 j=0;j<part;++j)if(same(partNames[j],partNames[part]))return fail(error,"motion_partition_duplicate");
        u32 count=xr_read_le16(p+at);at+=2;if(count>boneCount-total)return fail(error,"motion_partition_count");
        for(u32 j=0;j<count;++j){
            LPCSTR name;if(!text(p,bytes,at,name,128)||!*name||bytes-at<4)return fail(error,"motion_partition_bone");
            u32 index=xr_read_le32(p+at);at+=4;if(index>=boneCount||next.remap[index]!=0xffff)return fail(error,"motion_remap_index");
            u32 bone=boneCount;for(u32 b=0;b<boneCount;++b)if(!strcmp(name,boneNames[b])){bone=b;break;}
            if(bone==boneCount||used[bone])return fail(error,"motion_remap_name");used[bone]=true;next.remap[index]=u16(bone);++total;
        }
    }
    if(total!=boneCount||bytes-at<2)return fail(error,"motion_remap_incomplete");
    u32 count=xr_read_le16(p+at);at+=2;
    if(!count||count>=0x3fff||count>(bytes-at)/25)return fail(error,"motion_definition_count");
    next.definitions.reserve(count);xr_vector<LPCSTR> names;names.reserve(count);
    for(u32 i=0;i<count;++i){
        Definition d;if(!text(p,bytes,at,d.name,128)||!*d.name||bytes-at<24)return fail(error,"motion_definition_bounds");
        d.flags=xr_read_le32(p+at);d.target=xr_read_le16(p+at+4);d.motion=xr_read_le16(p+at+6);
        if(d.motion>=count||(d.target!=0xffff&&d.target>=((d.flags&1)?boneCount:next.parts)))return fail(error,"motion_definition_reference");
        if(!XrSkeletonBones::floats(p,bytes,at+8,4))return fail(error,"motion_definition_float");
        for(u32 f=0;f<4;++f){float scaled=XrSkeletonBones::number(p+at+8+4*f)*655.35f;
            if(scaled>=2147483648.f||scaled< -2147483648.f)return fail(error,"motion_definition_quantize");}
        at+=24;next.definitions.push_back(d);names.push_back(d.name);
    }
    if(at!=bytes)return fail(error,"motion_params_trailing");
    std::sort(names.begin(),names.end(),NameLess());
    for(u32 i=1;i<count;++i)if(same(names[i-1],names[i]))return fail(error,"motion_definition_duplicate");
    output=next;error="ok";return true;
}
struct Row {u8 flags;u32 rotations,rotationCrc,translationCrc;const u8* rotation;const u8* translation;float size[3],initial[3];};
inline bool row(const void* raw,u32 bytes,u32 frames,u32& position,Row& output,LPCSTR& error)
{
    const u8* p=static_cast<const u8*>(raw);u32 at=position;
    if(!p||!frames||frames>0xffffff||at>=bytes)return fail(error,"motion_row_header");
    Row next;ZeroMemory(&next,sizeof(next));next.flags=p[at++];next.rotations=(next.flags&2)?1:frames;
    if(!(next.flags&2)){if(bytes-at<4)return fail(error,"motion_rotation_crc_bounds");next.rotationCrc=xr_read_le32(p+at);at+=4;}
    if(next.rotations>(bytes-at)/8)return fail(error,"motion_rotation_bounds");
    next.rotation=p+at;u32 checksum=crc32(next.rotation,next.rotations*8);
    if(next.flags&2)next.rotationCrc=checksum;else if(next.rotationCrc!=checksum)return fail(error,"motion_rotation_crc");at+=next.rotations*8;
    if(next.flags&1){
        if(bytes-at<4)return fail(error,"motion_translation_crc_bounds");next.translationCrc=xr_read_le32(p+at);at+=4;
        if(frames>(bytes-at)/3)return fail(error,"motion_translation_bounds");next.translation=p+at;
        if(next.translationCrc!=crc32(next.translation,frames*3))return fail(error,"motion_translation_crc");at+=frames*3;
        if(!XrSkeletonBones::floats(p,bytes,at,6))return fail(error,"motion_translation_float");
        for(u32 i=0;i<3;++i)next.size[i]=XrSkeletonBones::number(p+at+4*i);at+=12;
    }else if(!XrSkeletonBones::floats(p,bytes,at,3))return fail(error,"motion_initial_float");
    for(u32 i=0;i<3;++i)next.initial[i]=XrSkeletonBones::number(p+at+4*i);at+=12;
    output=next;position=at;error="ok";return true;
}
inline s16 rotation_word(const u8* raw,u32 key,u32 component)
{u32 v=xr_read_le16(raw+key*8+component*2);return s16(v<0x8000?int(v):int(v)-65536);}
inline bool validate_record(const u8* record,u32 size,const Params& definitions,u32 i,LPCSTR& error)
{
    u32 pos=0;LPCSTR name;
    if(!text(record,size,pos,name,128)||!same(name,definitions.definitions[i].name)||size-pos<4)return fail(error,"motion_chunk_name");
    u32 frames=xr_read_le32(record+pos);pos+=4;Row checked;
    for(u32 b=0;b<definitions.bones;++b)if(!row(record,size,frames,pos,checked,error))return false;
    if(pos!=size)return fail(error,"motion_chunk_trailing");
    return true;
}
inline bool motions(const void* raw,u32 bytes,const Params& definitions,LPCSTR& error)
{
    const u8* p=static_cast<const u8*>(raw);if(!p)return fail(error,"motion_chunks_missing");
    u32 count=u32(definitions.definitions.size());xr_vector<const u8*> data(count+1,(const u8*)0);xr_vector<u32> lengths(count+1,0);u32 at=0;
    while(at<bytes){
        if(bytes-at<8)return fail(error,"motion_chunk_header");u32 id=xr_read_le32(p+at),size=xr_read_le32(p+at+4);at+=8;
        if(id>count||data[id]||size>bytes-at)return fail(error,"motion_chunk_bounds_or_id");data[id]=p+at;lengths[id]=size;at+=size;
    }
    if(!data[0]||lengths[0]!=4||xr_read_le32(data[0])!=count)return fail(error,"motion_chunk_count");
    for(u32 i=0;i<count;++i){
        if(!data[i+1])return fail(error,"motion_chunk_missing");const u8* record=data[i+1];if(!validate_record(record,lengths[i+1],definitions,i,error))return false;
    }
    error="ok";return true;
}
inline bool preflight(IReader& model,LPCSTR const* bones,u32 count,LPCSTR& error)
{
    u32 saved=model.tell();IReader* p=model.open_chunk(15);IReader* m=model.open_chunk(14);
    bool valid=false;
    if(!p||!m)fail(error,"motion_required_chunk_missing");
    else {Params checked;valid=params(p->pointer(),p->length(),bones,count,checked,error)&&motions(m->pointer(),m->length(),checked,error);}
    if(p)p->close();if(m)m->close();model.seek(saved);return valid;
}
}
