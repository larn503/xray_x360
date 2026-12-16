#ifndef XR_OGF_CHILDREN_LE_H
#define XR_OGF_CHILDREN_LE_H
#include "../../xrCore/xr_le_reader.h"

inline bool xr_ogf_children_validate_le(const unsigned char* bytes,unsigned size,
    unsigned available,unsigned* count)
{
    if (!bytes || !count || size<4) return false;
    const unsigned items=xr_read_le32(bytes);
    if (!items || items>available || items!=(size-4)/4 || (size-4)%4) return false;
    for (unsigned i=0;i<items;++i) {
        const unsigned id=xr_read_le32(bytes+4+i*4);
        if (id>=available) return false;
        for (unsigned j=0;j<i;++j) if (id==xr_read_le32(bytes+4+j*4)) return false;
    }
    *count=items;return true;
}
#endif
