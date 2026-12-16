#ifndef XR_OGF_SWI_LE_H
#define XR_OGF_SWI_LE_H
#include "../../xrCore/xr_le_reader.h"

struct xr_swi_window_fields {
    unsigned offset;
    unsigned short triangles,vertices;
};
inline bool xr_ogf_swi_window_le(const unsigned char* bytes,unsigned size,
    unsigned index,xr_swi_window_fields* output)
{
    if (!bytes || !output || size<20 || index>=(size-20)/8) return false;
    const unsigned char* record=bytes+20+index*8;
    xr_swi_window_fields decoded={xr_read_le32(record),xr_read_le16(record+4),xr_read_le16(record+6)};
    *output=decoded;return true;
}
inline bool xr_ogf_swi_validate_le(const unsigned char* bytes,unsigned size,
    unsigned vertices,unsigned indices,unsigned* count,
    const unsigned char* index_bytes=0,unsigned index_size=0)
{
    if (!bytes || !count || size<20 || !vertices || !indices) return false;
    const unsigned records=xr_read_le32(bytes+16);
    if (!records || records!=(size-20)/8 || (size-20)%8 ||
        (index_bytes && (index_size%2 || index_size/2!=indices))) return false;
    for (unsigned i=0;i<records;++i) {
        xr_swi_window_fields record;
        if (!xr_ogf_swi_window_le(bytes,size,i,&record) || !record.vertices ||
            record.vertices>vertices || record.offset>indices ||
            record.triangles>(indices-record.offset)/3) return false;
        if (index_bytes) for (unsigned j=0;j<unsigned(record.triangles)*3;++j)
            if (xr_read_le16(index_bytes+2*(record.offset+j))>=record.vertices) return false;
    }
    *count=records;return true;
}
#endif
