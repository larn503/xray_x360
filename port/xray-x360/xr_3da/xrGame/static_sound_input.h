#ifndef XR_STATIC_SOUND_INPUT_H
#define XR_STATIC_SOUND_INPUT_H
#include "../../xrCore/xr_chunk_header.h"

// Private original level.snd_static gate. Generic IReader scalar reads retain
// their existing semantics. No sound resources are created by this validator.
namespace xr_static_sound_input {
struct record {
    const char* name;
    u32 name_bytes;
    float position[3], volume, frequency;
    u32 times[6], consumed;
};

inline const char* read(IReader& input, record& output)
{
    if(input.length()<0 || input.tell()<0 || input.tell()>input.length())
        return "static_sound_reader_bounds";
    const u32 length=u32(input.length());
    if(!length)return "static_sound_record_missing";
    const u8* bytes=static_cast<const u8*>(input.pointer())-input.tell();
    const u8* payload=NULL;u32 payload_size=0,payload_at=0,at=0;
    while(at<length){
        xr_chunk_header chunk;
        if(!xr_decode_chunk_header(bytes+at,length-at,&chunk))
            return "static_sound_chunk_bounds";
        if(!payload && (chunk.raw_id&0x7fffffffu)==0){
            if(chunk.raw_id&0x80000000u)return "static_sound_record_compressed";
            payload=bytes+at+8;payload_at=at+8;payload_size=chunk.size;
        }
        at+=8+chunk.size;
    }
    if(!payload || !payload_size)return "static_sound_record_missing";
    const u8* nul=static_cast<const u8*>(memchr(payload,0,payload_size));
    if(!nul)return "static_sound_name_bounds";
    record value;value.name=reinterpret_cast<const char*>(payload);
    value.name_bytes=u32(nul-payload)+1;
    if(payload_size-value.name_bytes<44)return "static_sound_fields_bounds";
    float scalars[5];
    for(u32 i=0;i<5;++i){
        const u32 bits=xr_read_le32(payload+value.name_bytes+4*i);
        if((bits&0x7f800000u)==0x7f800000u)return "static_sound_scalar_nonfinite";
        memcpy(&scalars[i],&bits,4);
    }
    for(u32 i=0;i<3;++i)value.position[i]=scalars[i];
    value.volume=scalars[3];value.frequency=scalars[4];
    for(u32 i=0;i<6;++i)value.times[i]=xr_read_le32(payload+value.name_bytes+20+4*i);
    value.consumed=value.name_bytes+44;
    input.seek(int(payload_at+value.consumed));
    output=value;
    return NULL;
}

inline const char* validate_container(IReader& input,u32& object_count)
{
    if(input.length()<0 || input.tell()<0 || input.tell()>input.length())
        return "static_sound_container_reader_bounds";
    const u32 length=u32(input.length());
    if(!length){object_count=0;return NULL;}
    const u8* bytes=static_cast<const u8*>(input.pointer())-input.tell();
    u32 at=0,count=0;
    while(at<length){
        xr_chunk_header chunk;
        if(!xr_decode_chunk_header(bytes+at,length-at,&chunk))
            return "static_sound_object_bounds";
        if(chunk.raw_id&0x80000000u)return "static_sound_object_compressed";
        IReader child(const_cast<u8*>(bytes+at+8),int(chunk.size));
        record value;const char* error=read(child,value);
        if(error)return error;
        ++count;at+=8+chunk.size;
    }
    object_count=count;
    return NULL;
}
}
#endif
