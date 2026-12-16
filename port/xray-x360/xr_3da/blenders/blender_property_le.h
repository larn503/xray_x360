#ifndef XR_BLENDER_PROPERTY_LE_H
#define XR_BLENDER_PROPERTY_LE_H

#include "../../xrCore/xr_le_reader.h"
#include <string.h>

// PC property record: LE u32 tag, bounded NUL label, fixed typed payload,
// followed by token items for tag7. Supports actual selected material types;
// unsupported types fail explicitly instead of copying native structs.
template <typename reader_type>
inline bool xr_read_property_header_le(reader_type& reader, unsigned int* type)
{
    if (!type || reader.elapsed()<5) return false;
    const unsigned int start=reader.tell();
    unsigned char bytes[4];reader.r(bytes,4);
    const unsigned int decoded=xr_read_le32(bytes);
    for (unsigned int i=0;i<256 && reader.elapsed()>0;++i) {
        unsigned char ch;reader.r(&ch,1);
        if (!ch) { *type=decoded;return true; }
    }
    reader.seek(start);
    return false;
}

inline void xr_property_native_word(unsigned char* target, unsigned int value)
{
    memcpy(target,&value,4);
}

inline int xr_property_signed_word(unsigned int value)
{
    int result;memcpy(&result,&value,4);return result;
}

template <typename reader_type>
inline bool xr_read_property_le(reader_type& reader, unsigned int expected,
    void* output, unsigned int size)
{
    if ((!output && size) || size>64) return false;
    const unsigned int start=reader.tell();
    unsigned int type=0;
    unsigned char bytes[64],native[64];
    bool valid=false;
    do {
        if (!xr_read_property_header_le(reader,&type) || type!=expected) break;
        unsigned int required=0;
        switch (type) {
        case 0: required=0;break; // marker
        case 1: case 2: case 3: case 9: case 10: required=64;break; // fixed string64
        case 4: case 5: required=12;break; // integer/float value,min,max
        case 6: required=4;break; // BOOL, preserve original nonzero semantics
        case 7: required=8;break; // selected token ID,count
        default: break;
        }
        if ((type!=0 && required==0) || required!=size ||
            reader.elapsed()<static_cast<int>(required)) break;
        if (required) reader.r(bytes,required);
        if (type==1 || type==2 || type==3 || type==9 || type==10) {
            if (!memchr(bytes,0,64)) break;
            memcpy(native,bytes,64);
        } else {
            for (unsigned int i=0;i<required;i+=4)
                xr_property_native_word(native+i,xr_read_le32(bytes+i));
        }
        if (type==4) {
            const int value=xr_property_signed_word(xr_read_le32(bytes));
            const int minimum=xr_property_signed_word(xr_read_le32(bytes+4));
            const int maximum=xr_property_signed_word(xr_read_le32(bytes+8));
            if (value<minimum || value>maximum) break;
        } else if (type==5) {
            bool finite=true;
            for (unsigned int i=0;i<12;i+=4)
                if ((xr_read_le32(bytes+i)&0x7F800000u)==0x7F800000u) finite=false;
            if (!finite) break;
            float values[3];memcpy(values,native,12);
            if (values[0]<values[1] || values[0]>values[2]) break;
        } else if (type==7) {
            const unsigned int selected=xr_read_le32(bytes),count=xr_read_le32(bytes+4);
            // Explicit native target bound; never truncate oversized tables.
            if (!count || count>1024 || count>static_cast<unsigned int>(reader.elapsed())/68) break;
            unsigned int ids[1024];
            bool selected_found=false,items_valid=true;
            for (unsigned int i=0;i<count;++i) {
                unsigned char item[68];reader.r(item,sizeof(item));
                ids[i]=xr_read_le32(item);
                if (!memchr(item+4,0,64)) { items_valid=false;break; }
                for (unsigned int j=0;j<i;++j) if (ids[j]==ids[i]) items_valid=false;
                if (!items_valid) break;
                if (ids[i]==selected) selected_found=true;
            }
            if (!items_valid || !selected_found) break;
        }
        if (required) memcpy(output,native,required);
        valid=true;
    } while(false);
    if (!valid) reader.seek(start);
    return valid;
}
#endif
