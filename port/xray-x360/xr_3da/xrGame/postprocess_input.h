#ifndef XR_POSTPROCESS_INPUT_H
#define XR_POSTPROCESS_INPUT_H
#include "../object_motion_input.h"

namespace xr_postprocess_input {
typedef xr_object_motion_input::cursor cursor;
struct info {u32 bytes,envelopes,keys;info():bytes(0),envelopes(0),keys(0){}};
inline const char* envelope(cursor& data,info& value){
    xr_object_motion_input::envelope_info record;
    const char* error=xr_object_motion_input::envelope(data,false,record);
    if(error)return error;
    ++value.envelopes;value.keys+=record.count;return NULL;
}
inline const char* color(cursor& data,info& value){
    float base;
    if(!data.scalar(base))return "postprocess_color_bounds";
    if(!xr_object_motion_input::finite(base))return "postprocess_color_nonfinite";
    for(u32 i=0;i<3;++i){const char* error=envelope(data,value);if(error)return error;}
    return NULL;
}
inline const char* validate_bytes(const u8* bytes,u32 size,info& output,bool color_only){
    cursor data(bytes,size);info value;
    if(color_only){const char* error=color(data,value);if(error)return error;}
    else {
        u32 version;
        if(!data.dword(version))return "postprocess_version_bounds";
        if(version!=1)return "postprocess_version";
        for(u32 i=0;i<3;++i){const char* error=color(data,value);if(error)return error;}
        for(u32 i=0;i<7;++i){const char* error=envelope(data,value);if(error)return error;}
    }
    value.bytes=data.at;output=value;return NULL;
}
inline const char* validate(IReader& input,info& output,bool color_only=false){
    if(input.tell()<0||input.elapsed()<0)return "postprocess_reader_bounds";
    return validate_bytes(static_cast<const u8*>(input.pointer()),u32(input.elapsed()),output,color_only);
}
}
#endif
