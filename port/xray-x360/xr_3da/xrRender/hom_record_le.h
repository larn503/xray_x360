#pragma once
#include <string.h>

namespace XrHOM {
typedef char scalar_widths[(sizeof(unsigned)==4 && sizeof(float)==4)?1:-1];
struct Record { float vertices[9];unsigned flags; };
inline unsigned word(const unsigned char* p)
{
    return unsigned(p[0])|(unsigned(p[1])<<8)|(unsigned(p[2])<<16)|(unsigned(p[3])<<24);
}
inline bool decode(const void* source,unsigned bytes,Record* output,const char*& error,unsigned* bad_field=0)
{
    if(!source || !output || bytes!=40){error="record_span";return false;}
    const unsigned char* data=static_cast<const unsigned char*>(source);Record next;
    for(unsigned i=0;i<9;++i){
        const unsigned raw=word(data+4*i);
        if((raw&0x7f800000u)==0x7f800000u){if(bad_field)*bad_field=i;error="coordinate_nonfinite";return false;}
        memcpy(next.vertices+i,&raw,4);
    }
    next.flags=word(data+36);*output=next;error=0;return true;
}
inline bool records(const void* source,unsigned bytes,unsigned& count,const char*& error,unsigned& bad_record,unsigned& bad_field)
{
    if(!source || !bytes || bytes>16u*1024*1024 || bytes%40){error="chunk_span";return false;}
    const unsigned char* data=static_cast<const unsigned char*>(source);const unsigned total=bytes/40;
    Record value;
    for(unsigned i=0;i<total;++i){
        if(!decode(data+40*i,40,&value,error,&bad_field)){bad_record=i;return false;}
    }
    count=total;error=0;return true;
}
}
