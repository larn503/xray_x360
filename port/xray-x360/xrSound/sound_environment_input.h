#pragma once
#include "../xrCore/xr_le_reader.h"

namespace xr_sound_environment_input {
struct fields {
    u32 version;const char* name;u32 name_bytes,consumed;
    float values[12];u32 environment;bool has_environment;
};
struct result {
    bool good;const char* diagnostic;
    result(bool valid,const char* reason=NULL):good(valid),diagnostic(reason){}
};
inline result read(IReader& input,fields& output)
{
    const int position=input.tell(),length=input.length();
    if(position<0 || length<position)return result(false,"sound_environment_reader_position");
    const u32 size=u32(length-position);
    if(size<4)return result(false,"sound_environment_record_bounds");
    const u8* bytes=static_cast<const u8*>(input.pointer());
    const u32 version=xr_read_le32(bytes);
    if(version!=3 && version!=4)return result(false,"sound_environment_version");
    u32 end=4;while(end<size && bytes[end])++end;
    if(end==size)return result(false,"sound_environment_name_bounds");
    const u32 fixed=48+(version==4?4:0);
    if(size-end-1<fixed)return result(false,"sound_environment_record_bounds");
    fields parsed;memset(&parsed,0,sizeof(parsed));
    parsed.version=version;parsed.name=reinterpret_cast<const char*>(bytes+4);
    parsed.name_bytes=end-4;parsed.consumed=end+1+fixed;parsed.has_environment=version==4;
    for(u32 i=0;i<12;++i){
        const u32 bits=xr_read_le32(bytes+end+1+4*i);
        if((bits&0x7f800000u)==0x7f800000u)return result(false,"sound_environment_nonfinite");
        memcpy(parsed.values+i,&bits,sizeof(bits));
    }
    if(parsed.has_environment)parsed.environment=xr_read_le32(bytes+end+49);
    output=parsed;input.advance(int(parsed.consumed));return result(true);
}

// Full non-consuming preflight. The caller may allocate the actual library
// only after every envelope and record has been checked successfully.
inline result library(IReader& input,u32& count)
{
    const int position=input.tell(),length=input.length();
    if(position<0 || length<position)return result(false,"sound_environment_reader_position");
    const u32 size=u32(length-position);u8* bytes=static_cast<u8*>(input.pointer());
    u32 at=0,records=0;
    while(at<size){
        if(size-at<8)return result(false,"sound_environment_chunk_bounds");
        const u32 id=xr_read_le32(bytes+at),payload=xr_read_le32(bytes+at+4);
        if(id&0x80000000u)return result(false,"sound_environment_compression_unsupported");
        if(id!=records)return result(false,"sound_environment_chunk_sequence");
        if(payload>size-at-8)return result(false,"sound_environment_chunk_bounds");
        if(records>=65535)return result(false,"sound_environment_record_count");
        IReader record(bytes+at+8,int(payload));fields value;
        const result parsed=read(record,value);if(!parsed.good)return parsed;
        ++records;at+=8+payload;
    }
    if(!records)return result(false,"sound_environment_empty_library");
    count=records;return result(true);
}
}
