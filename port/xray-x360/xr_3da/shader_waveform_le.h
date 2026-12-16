#ifndef XR_SHADER_WAVEFORM_LE_H
#define XR_SHADER_WAVEFORM_LE_H
#include "../xrCore/xr_le_reader.h"
#include <string.h>

struct xr_shader_waveform_fields {
    unsigned int function;
    float arguments[4];
};
struct xr_shader_constant_fields { xr_shader_waveform_fields waves[4]; };
struct xr_shader_matrix_fields {
    unsigned int mode, mask;
    xr_shader_waveform_fields waves[5];
};

inline bool xr_decode_shader_wave_le(const unsigned char* bytes, xr_shader_waveform_fields& output)
{
    const unsigned int function=xr_read_le32(bytes);
    if(function>5)return false;
    xr_shader_waveform_fields fields;fields.function=function;
    for(unsigned int i=0;i<4;++i){
        const unsigned int bits=xr_read_le32(bytes+4+i*4);
        if((bits&0x7f800000u)==0x7f800000u)return false;
        typedef char float_must_be_four_bytes[sizeof(float)==4?1:-1];
        memcpy(&fields.arguments[i],&bits,4);
    }
    output=fields;return true;
}
inline bool xr_decode_shader_constant_le(const unsigned char* bytes,unsigned int size,xr_shader_constant_fields* output)
{
    if(!bytes||!output||size!=80)return false;
    xr_shader_constant_fields fields;
    for(unsigned int i=0;i<4;++i)if(!xr_decode_shader_wave_le(bytes+i*20,fields.waves[i]))return false;
    *output=fields;return true;
}
inline bool xr_decode_shader_matrix_le(const unsigned char* bytes,unsigned int size,xr_shader_matrix_fields* output)
{
    if(!bytes||!output||size!=108)return false;
    xr_shader_matrix_fields fields;fields.mode=xr_read_le32(bytes);fields.mask=xr_read_le32(bytes+4);
    if(fields.mode>4||(fields.mask&~7u))return false;
    for(unsigned int i=0;i<5;++i)if(!xr_decode_shader_wave_le(bytes+8+i*20,fields.waves[i]))return false;
    *output=fields;return true;
}
template<typename reader_type>
inline bool xr_read_shader_constant_le(reader_type& reader,xr_shader_constant_fields* output)
{
    if(!output||reader.elapsed()<80)return false;
    const unsigned int start=reader.tell();unsigned char bytes[80];reader.r(bytes,80);
    if(!xr_decode_shader_constant_le(bytes,80,output)){reader.seek(start);return false;}
    return true;
}
template<typename reader_type>
inline bool xr_read_shader_matrix_le(reader_type& reader,xr_shader_matrix_fields* output)
{
    if(!output||reader.elapsed()<108)return false;
    const unsigned int start=reader.tell();unsigned char bytes[108];reader.r(bytes,108);
    if(!xr_decode_shader_matrix_le(bytes,108,output)){reader.seek(start);return false;}
    return true;
}
#endif
