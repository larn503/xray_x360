#include "stdafx.h"
#include "shader_library_le.h"
#include "shader_waveform_le.h"
#include "blenders/blender_description_le.h"
#include "blenders/blender_property_le.h"
#include "blenders/Blender_CLSID.h"

namespace {
struct span { const unsigned char* bytes; unsigned int size; };
struct name_ref { const char* text; };
struct name_less {
    bool operator()(const name_ref& a,const name_ref& b) const { return strcmp(a.text,b.text)<0; }
};
bool fail(const char** error,const char* reason) { if(error)*error=reason;return false; }
bool string_at(span source,unsigned int& at,unsigned int maximum,name_ref& name) {
    if(at>=source.size)return false;
    const unsigned int available=source.size-at;
    const unsigned int limit=available<maximum?available:maximum;
    const unsigned char* end=(const unsigned char*)memchr(source.bytes+at,0,limit);
    if(!end||end==source.bytes+at)return false;
    name.text=(const char*)source.bytes+at;at=unsigned(end-source.bytes)+1;return true;
}
bool unique_names(xr_vector<name_ref> names) {
    std::sort(names.begin(),names.end(),name_less());
    for(unsigned int i=1;i<names.size();++i)if(!strcmp(names[i-1].text,names[i].text))return false;
    return true;
}
bool numbers(span source,bool matrix,unsigned int& count,const char** error) {
    unsigned int at=0;xr_vector<name_ref> names;
    while(at<source.size) {
        name_ref name;
        if(!string_at(source,at,256,name))return fail(error,"numeric_name");
        if(!stricmp(name.text,"$null"))return fail(error,"reserved_numeric_name");
        const unsigned int size=matrix?108:80;
        if(size>source.size-at)return fail(error,"numeric_extent");
        xr_shader_matrix_fields m;xr_shader_constant_fields c;
        if(matrix?!xr_decode_shader_matrix_le(source.bytes+at,size,&m):!xr_decode_shader_constant_le(source.bytes+at,size,&c))return fail(error,"numeric_fields");
        at+=size;names.push_back(name);
    }
    if(!unique_names(names))return fail(error,"duplicate_numeric_name");
    count=unsigned(names.size());return true;
}
// Exact tag order from the actual eighteen R1 Load implementations. This is
// schema metadata, not a Blender factory or substitute Load/Compile method.
bool schema(CLASS_ID cls,unsigned short version,unsigned char* tags,unsigned int& count,const char** error) {
    static const unsigned char base[]={0,4,6,0,3,1};
    static const unsigned char aref[]={4,6},model[]={6,4},env[]={0,3,1,6};
    static const unsigned char laemb[]={0,3,1,2},detail[]={6},tree[]={6,6},factor[]={2};
    static const unsigned char bmmd[]={0,3,1,3,3,3,3};
    static const unsigned char screen2[]={7,4,6,6,6,6},screen[]={7,6,4,6,6,6,6},particle[]={7,6,4};
    const unsigned char* suffix=NULL;unsigned int extra=0;unsigned int maximum=0,minimum=0;
    switch(cls) {
    case B_DEFAULT:case B_VERT:case B_BLUR:case B_SCREEN_GRAY:case B_SHADOW_WORLD:break;
    case B_DEFAULT_AREF:case B_VERT_AREF:maximum=1;suffix=aref;extra=version?2:1;break;
    case B_MODEL:maximum=1;suffix=model;extra=version?2:0;break;
    case B_LmEbB:case B_MODEL_EbB:maximum=1;suffix=env;extra=version?4:3;break;
    case B_LaEmB:suffix=laemb;extra=4;break;
    case B_DETAIL:suffix=detail;extra=1;break;
    case B_TREE:maximum=1;suffix=tree;extra=version?2:1;break;
    case B_EDITOR_WIRE:case B_EDITOR_SEL:suffix=factor;extra=1;break;
    case B_BmmD:maximum=3;suffix=bmmd;extra=version<3?3:7;break;
    case B_SCREEN_SET:minimum=2;maximum=4;suffix=version==2?screen2:screen;extra=version==2?6:7;break;
    case B_PARTICLE:suffix=particle;extra=3;break;
    default:return fail(error,"unsupported_blender_class");
    }
    if(version<minimum||version>maximum)return fail(error,"unsupported_blender_version");
    CopyMemory(tags,base,sizeof(base));count=sizeof(base);
    if(extra){CopyMemory(tags+count,suffix,extra);count+=extra;}
    return true;
}
bool blender(span source,xr_shader_library_info& info,name_ref& name,const char** error) {
    xr_blender_description_fields description;
    if(source.size<176||!xr_decode_blender_description_le(source.bytes,176,&description))return fail(error,"blender_description");
    const CLASS_ID cls=(CLASS_ID(description.class_high)<<32)|description.class_low;
    unsigned char tags[24];unsigned int count=0;
    if(!schema(cls,description.version,tags,count,error))return false;
    IReader reader((void*)(source.bytes+176),source.size-176);
    for(unsigned int i=0;i<count;++i) {
        unsigned char value[64];unsigned int size=0;
        switch(tags[i]) {
        case 0:size=0;break;
        case 1:case 2:case 3:size=64;break;
        case 4:size=12;break;
        case 6:size=4;break;
        case 7:size=8;break;
        default:return fail(error,"internal_property_schema");
        }
        if(!xr_read_property_le(reader,tags[i],value,size))return fail(error,"blender_property");
        if(i==1){int priority;CopyMemory(&priority,value,4);if(priority<0||priority>3)return fail(error,"blender_priority");}
        if(tags[i]==7){
            unsigned int selected;CopyMemory(&selected,value,4);
            if(selected>(cls==B_SCREEN_SET?9u:5u))return fail(error,"blender_blend_mode");
        }
        ++info.properties;
    }
    if(!reader.eof())return fail(error,"blender_trailing_data");
    name.text=(const char*)source.bytes+8;return true;
}
bool blenders(span source,xr_shader_library_info& info,xr_vector<name_ref>& names,const char** error) {
    unsigned int at=0,expected=0;
    while(at<source.size) {
        if(source.size-at<8)return fail(error,"blender_chunk_header");
        const unsigned int id=xr_read_le32(source.bytes+at),size=xr_read_le32(source.bytes+at+4);at+=8;
        if(id!=expected)return fail(error,"blender_chunk_id");
        if(size>source.size-at)return fail(error,"blender_chunk_extent");
        span child={source.bytes+at,size};name_ref name;
        if(!blender(child,info,name,error))return false;
        names.push_back(name);at+=size;++expected;
    }
    if(!unique_names(names))return fail(error,"duplicate_blender_name");
    info.blenders=expected;return true;
}
bool editor(span source,const xr_vector<name_ref>& names,unsigned int& count,const char** error) {
    if(source.size<4)return fail(error,"editor_count");
    const unsigned int items=xr_read_le32(source.bytes);
    if(items!=names.size())return fail(error,"editor_count");
    unsigned int at=4;
    for(unsigned int i=0;i<items;++i) {
        name_ref name;
        if(!string_at(source,at,128,name)||strcmp(name.text,names[i].text))return fail(error,"editor_name");
    }
    if(at!=source.size)return fail(error,"editor_trailing_data");
    count=items;return true;
}
}

bool xr_preflight_shader_library_bytes(const unsigned char* bytes,unsigned int size,
    xr_shader_library_info* output,const char** error)
{
    if(error)*error=NULL;
    if(!bytes||!output||size>0x7fffffffu)return fail(error,"invalid_arguments");
    span table[4];bool seen[4]={false,false,false,false};unsigned int at=0;
    while(at<size) {
        if(size-at<8)return fail(error,"top_chunk_header");
        const unsigned int id=xr_read_le32(bytes+at),length=xr_read_le32(bytes+at+4);at+=8;
        if(id>3)return fail(error,"top_chunk_id");
        if(seen[id])return fail(error,"duplicate_top_chunk");
        if(length>size-at)return fail(error,"top_chunk_extent");
        table[id].bytes=bytes+at;table[id].size=length;seen[id]=true;at+=length;
    }
    if(!seen[0]||!seen[1]||!seen[2])return fail(error,"missing_top_chunk");
    xr_shader_library_info info={0,0,0,0,0};xr_vector<name_ref> names;
    if(!numbers(table[0],false,info.constants,error)||!numbers(table[1],true,info.matrices,error)||!blenders(table[2],info,names,error))return false;
    if(seen[3]&&!editor(table[3],names,info.editor_names,error))return false;
    *output=info;return true;
}

bool xr_preflight_shader_library_le(IReader* reader,xr_shader_library_info* output,const char** error)
{
    if(error)*error=NULL;
    if(!reader||reader->length()<0||reader->tell()<0||reader->tell()>reader->length())return fail(error,"invalid_reader");
    const unsigned char* cursor=(const unsigned char*)reader->pointer();
    if(!cursor)return fail(error,"invalid_reader");
    return xr_preflight_shader_library_bytes(cursor-reader->tell(),reader->length(),output,error);
}
