#include "../../xrCore/xrCore.h"
#include "../../xrCore/xr_le_reader.h"
#include "ef_reader_xbox.h"

#ifdef _XBOX
namespace XrEvaluation {
u32 word(const u8* data){return xr_read_le32(data);}
float real(const u8* data){const u32 bits=word(data);float value;CopyMemory(&value,&bits,4);return value;}
namespace {
bool finite(const u8* data){return (word(data)&0x7f800000u)!=0x7f800000u;}
}
bool validate(const void* source,u32 bytes,View& result,LPCSTR& error){
    error="efd_header_bounds";if(!source||bytes<12)return false;
    const u8* data=(const u8*)source;View view;ZeroMemory(&view,sizeof(view));view.data=data;view.bytes=bytes;
    if(word(data)!=1||word(data+4)!=1){error="efd_version_or_format";return false;}
    view.variables=word(data+8);u32 at=12;
    if(!view.variables||view.variables>(bytes-at)/8){error="efd_variable_bounds";return false;}
    view.ranges=data+at;at+=view.variables*4;view.types=data+at;at+=view.variables*4;
    for(u32 i=0;i<view.variables;++i){
        if(!word(view.ranges+i*4)){error="efd_zero_range";return false;}
        if(word(view.types+i*4)>=128){error="efd_variable_type";return false;}
    }
    if(bytes-at<16){error="efd_function_header_bounds";return false;}
    view.function_type=word(data+at);if(view.function_type>=128){error="efd_function_type";return false;}at+=4;
    if(!finite(data+at)||!finite(data+at+4)){error="efd_result_nonfinite";return false;}
    view.minimum=real(data+at);view.maximum=real(data+at+4);at+=8;
    if(view.minimum>view.maximum){error="efd_result_order";return false;}
    view.pattern_count=word(data+at);at+=4;view.patterns=data+at;
    if(!view.pattern_count||view.pattern_count>(bytes-at)/8){error="efd_pattern_bounds";return false;}
    const u32 maximum_parameters=bytes/4;u32 total=0;
    for(u32 i=0;i<view.pattern_count;++i){
        if(bytes-at<4){error="efd_cardinality_bounds";return false;}
        const u32 count=word(data+at);at+=4;
        if(!count||count>(bytes-at)/4){error="efd_cardinality_bounds";return false;}
        u32 product=1;
        for(u32 j=0;j<count;++j){
            const u32 index=word(data+at);at+=4;
            if(index>=view.variables){error="efd_variable_index";return false;}
            const u32 range=word(view.ranges+index*4);
            if(product>maximum_parameters/range){error="efd_complexity_bounds";return false;}product*=range;
        }
        if(product>maximum_parameters-total){error="efd_parameter_sum";return false;}total+=product;
    }
    view.parameter_count=total;view.parameters=data+at;
    if(u64(total)*4!=bytes-at){error="efd_parameter_extent";return false;}
    for(u32 i=0;i<total;++i)if(!finite(view.parameters+i*4)){error="efd_parameter_nonfinite";return false;}
    result=view;error="ok";return true;
}
bool validate(IReader& reader,View& result,LPCSTR& error){
    if(reader.tell()!=0||reader.length()<0){error="reader_position";return false;}
    return validate(reader.pointer(),u32(reader.length()),result,error);
}
}
#endif
