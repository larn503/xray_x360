#ifndef XR_LIGHT_ANIMATION_INPUT_H
#define XR_LIGHT_ANIMATION_INPUT_H
#include "../xrCore/xr_chunk_header.h"
#include <float.h>

// Private light-library validation. No generic reader or Windows path changes.
namespace xr_light_animation_input {
inline u32 read_u32(IReader& input){u8 raw[4];input.r(raw,4);return xr_read_le32(raw);}
inline u16 read_u16(IReader& input){u8 raw[2];input.r(raw,2);return xr_read_le16(raw);}
inline float read_float(IReader& input){const u32 bits=read_u32(input);float value;memcpy(&value,&bits,4);return value;}
struct span {const u8* data;u32 size;bool found;};
inline const char* lookup(const u8* data,u32 size,u32 wanted,span& output)
{
    span value={NULL,0,false};u32 pos=0;
    while(pos<size){
        xr_chunk_header h;
        if(!xr_decode_chunk_header(data+pos,size-pos,&h))return "light_animation_chunk_bounds";
        if((h.raw_id&0x7fffffffu)==wanted){
            if(value.found)return "light_animation_duplicate_used_chunk";
            if(h.raw_id&0x80000000u)return "light_animation_used_compression";
            value.data=data+pos+8;value.size=h.size;value.found=true;
        }
        pos+=8+h.size;
    }
    output=value;return NULL;
}
inline const char* record(const u8* data,u32 size)
{
    span common,keys;const char* error=lookup(data,size,1,common);if(error)return error;
    error=lookup(data,size,2,keys);if(error)return error;
    if(!common.found || !keys.found)return "light_animation_missing_used_chunk";
    u32 end=0;while(end<common.size && common.data[end])++end;
    if(end==common.size)return "light_animation_name_termination";
    if(common.size-end-1<8)return "light_animation_common_bounds";
    const u32 bits=xr_read_le32(common.data+end+1);
    if((bits&0x7f800000u)==0x7f800000u || (bits&0x80000000u) || !(bits&0x7fffffffu))
        return "light_animation_fps";
    const u32 frames=xr_read_le32(common.data+end+5);
    if(!frames || frames>0x7fffffffu)return "light_animation_frame_count";
    // Require normal fps before the original float period/fmod calculation.
    if(!(bits&0x7f800000u))return "light_animation_period";
    float fps;memcpy(&fps,&bits,4);
    const double period=double(frames)/double(fps);
    // X-Ray redefines FLT_MIN as -max(), so use the actual positive normal limit.
    if(!(period>=double((std::numeric_limits<float>::min)()) &&
         period<=double((std::numeric_limits<float>::max)())))return "light_animation_period";
    if(keys.size<4)return "light_animation_key_count_bounds";
    const u32 count=xr_read_le32(keys.data);
    if(count>0x7fffffffu || count>(keys.size-4)/8)return "light_animation_key_table_bounds";
    // Key values/colors remain opaque32 here: original signed map/last-write
    // semantics and out-of-period interpolation endpoints must be preserved.
    return NULL;
}
inline const char* reader_span(IReader& input,const u8*& data,u32& size)
{
    if(input.tell()<0 || input.length()<input.tell() || input.length()<0)
        return "light_animation_reader_bounds";
    size=u32(input.length());data=size?static_cast<const u8*>(input.pointer())-input.tell():NULL;
    return NULL;
}
inline const char* validate_record(IReader& input)
{
    const u8* data;u32 size;const char* error=reader_span(input,data,size);
    return error?error:record(data,size);
}
inline const char* validate_library(IReader& input,u32& output_count)
{
    const u8* data;u32 size;const char* error=reader_span(input,data,size);if(error)return error;
    span version,list;error=lookup(data,size,0,version);if(error)return error;
    error=lookup(data,size,1,list);if(error)return error;
    if(version.found){
        if(version.size<2)return "light_animation_version_bounds";
        if(xr_read_le16(version.data)>1)return "light_animation_version";
    }
    if(!list.found){output_count=0;return NULL;}
    u32 pos=0,count=0,empty=0;
    while(pos<list.size){
        xr_chunk_header h;
        if(!xr_decode_chunk_header(list.data+pos,list.size-pos,&h))return "light_animation_item_bounds";
        if(h.raw_id&0x80000000u)return "light_animation_used_compression";
        if(h.size){error=record(list.data+pos+8,h.size);if(error)return error;++count;}
        else if(++empty>1)return "light_animation_empty_item";
        pos+=8+h.size;
    }
    // Structure/fields are fully bounded before any scratch or map allocation.
    xr_vector<u8> seen((count+7)/8,0);bool terminator=false;pos=0;
    while(pos<list.size){
        xr_chunk_header h;
        if(!xr_decode_chunk_header(list.data+pos,list.size-pos,&h))return "light_animation_item_bounds";
        if(h.raw_id<count){
            if(!h.size)return "light_animation_empty_nonterminal";
            const u32 index=h.raw_id>>3;const u8 bit=u8(1u<<(h.raw_id&7));
            if(seen[index]&bit)return "light_animation_duplicate_item";
            seen[index]|=bit;
        }else{
            if(h.raw_id!=count || h.size || terminator)return "light_animation_item_gap";
            terminator=true;
        }
        pos+=8+h.size;
    }
    output_count=count;return NULL;
}
}
#endif
