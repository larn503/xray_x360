#ifndef XR_ENVIRONMENT_MODIFIER_INPUT_H
#define XR_ENVIRONMENT_MODIFIER_INPUT_H
#include "../xrCore/xr_chunk_header.h"

namespace xr_environment_modifier_input {
struct record {float fields[19];};
inline const char* read(IReader& input,record& output)
{
    if(input.tell()<0 || input.length()<input.tell() || input.elapsed()<76)
        return "environment_modifier_fields_bounds";
    const u8* bytes=static_cast<const u8*>(input.pointer());record value;
    for(u32 i=0;i<19;++i){
        const u32 bits=xr_read_le32(bytes+4*i);
        if((bits&0x7f800000u)==0x7f800000u)return "environment_modifier_nonfinite";
        memcpy(&value.fields[i],&bits,4);
    }
    input.advance(76);output=value;return NULL;
}
struct span {const u8* data;u32 size,raw_id;bool found;};
inline const char* lookup(const u8* bytes,u32 length,u32 id,span& output)
{
    span value={NULL,0,0,false};u32 at=0;
    while(at<length){
        xr_chunk_header chunk;
        if(!xr_decode_chunk_header(bytes+at,length-at,&chunk))
            return "environment_modifier_chunk_bounds";
        if(!value.found && (chunk.raw_id&0x7fffffffu)==id){
            value.data=bytes+at+8;value.size=chunk.size;value.raw_id=chunk.raw_id;value.found=true;
        }
        at+=8+chunk.size;
    }
    output=value;return NULL;
}
inline const char* validate_container(IReader& input,u32& count)
{
    if(input.tell()<0 || input.length()<input.tell())return "environment_modifier_reader_bounds";
    const u32 length=u32(input.length());
    if(!length){count=0;return NULL;}
    const u8* bytes=static_cast<const u8*>(input.pointer())-input.tell();u32 id=0;
    for(;;){
        span item;const char* error=lookup(bytes,length,id,item);if(error)return error;
        if(!item.found || !item.size){count=id;return NULL;}
        if(item.raw_id&0x80000000u)return "environment_modifier_compressed";
        IReader child(const_cast<u8*>(item.data),int(item.size));record value;
        error=read(child,value);if(error)return error;
        ++id;
    }
}
}
#endif
