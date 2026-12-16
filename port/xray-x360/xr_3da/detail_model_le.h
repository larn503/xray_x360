#ifndef XR_DETAIL_MODEL_LE_H
#define XR_DETAIL_MODEL_LE_H
#include "../xrCore/xrCore.h"
#include "../xrCore/xr_le_reader.h"
#include <stddef.h>

struct xr_detail_model_le_info {
    char shader[256],texture[256];
    unsigned flags,vertices,indices,vertex_offset,index_offset,total_bytes;
    float min_scale,max_scale;
};

inline float xr_detail_float_le(const unsigned char* p)
{
    typedef char float_size[(sizeof(float)==4 && sizeof(unsigned)==4)?1:-1];
    union {unsigned bits;float value;} decoded;
    decoded.bits=xr_read_le32(p);return decoded.value;
}

namespace xr_detail_le_private {
inline bool fail(const char** reason,const char* text){if(reason)*reason=text;return false;}
inline bool read_name(const unsigned char* data,unsigned size,unsigned& at,char (&out)[256])
{
    const unsigned first=at;
    while(at<size && at-first<256){
        const unsigned char value=data[at++];
        if(!value){if(at-first==1)return false;memcpy(out,data+first,at-first);return true;}
    }
    return false;
}
inline bool finite_field(const unsigned char* p){return (xr_read_le32(p)&0x7f800000u)!=0x7f800000u;}
}

// Validate the entire original file/chunk before any shader or allocation.
// Failure writes only the optional reason; source and output remain intact.
inline bool xr_preflight_detail_model_bytes(const unsigned char* data,unsigned size,
    xr_detail_model_le_info* output,const char** reason)
{
    using namespace xr_detail_le_private;
    if(!data || !output)return fail(reason,"detail model null input/output");
    const size_t source_address=(size_t)data,output_address=(size_t)output;
    if((output_address>=source_address && output_address-source_address<size) ||
       (source_address>=output_address && source_address-output_address<sizeof(*output)))
        return fail(reason,"detail model overlapping input/output");
    xr_detail_model_le_info value;memset(&value,0,sizeof(value));unsigned at=0;
    if(!read_name(data,size,at,value.shader) || !read_name(data,size,at,value.texture))
        return fail(reason,"detail model unterminated/empty/oversized name");
    if(size-at<20)return fail(reason,"detail model truncated header");
    if(!finite_field(data+at+4) || !finite_field(data+at+8))return fail(reason,"detail model nonfinite scale");
    value.flags=xr_read_le32(data+at);value.min_scale=xr_detail_float_le(data+at+4);value.max_scale=xr_detail_float_le(data+at+8);
    value.vertices=xr_read_le32(data+at+12);value.indices=xr_read_le32(data+at+16);at+=20;
    if(value.min_scale<0 || value.max_scale<=0 || value.min_scale>value.max_scale)
        return fail(reason,"detail model invalid scale range");
    if(!value.vertices || value.vertices>65536 || !value.indices || value.indices%3)
        return fail(reason,"detail model invalid vertex/triangle count");
    value.vertex_offset=at;
    if(value.vertices>(size-at)/20)return fail(reason,"detail model truncated vertices");
    at+=value.vertices*20;value.index_offset=at;
    if(value.indices>(size-at)/2)return fail(reason,"detail model truncated indices");
    if(value.indices*2!=size-at)return fail(reason,"detail model trailing bytes");
    for(unsigned i=0;i<value.vertices*5;++i)
        if(!finite_field(data+value.vertex_offset+i*4))return fail(reason,"detail model nonfinite vertex");
    for(unsigned i=0;i<value.indices;++i)
        if(xr_read_le16(data+value.index_offset+i*2)>=value.vertices)
            return fail(reason,"detail model index outside vertices");
    value.total_bytes=size;*output=value;if(reason)*reason=NULL;return true;
}

// Use the actual remaining IReader view, preserving its cursor on both outcomes.
inline bool xr_preflight_detail_model_le(IReader* reader,
    xr_detail_model_le_info* output,const char** reason)
{
    if(!reader || reader->tell()<0 || reader->tell()>reader->length())
        return xr_detail_le_private::fail(reason,"detail model invalid reader");
    return xr_preflight_detail_model_bytes((const unsigned char*)reader->pointer(),
        reader->length()-reader->tell(),output,reason);
}
#endif
