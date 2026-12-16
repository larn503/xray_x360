#ifndef XR_OGF_TREE_LOD_LE_H
#define XR_OGF_TREE_LOD_LE_H

#include "ogf_header_le.h"

// Original Windows R1 layouts measured in Release/Debug: tree matrix64 + two
// five-float colors20 each; LOD vertex28 = float3/float2/u32/u8/three pad bytes.
// These are wire offsets, not sizeof(native engine classes).
struct xr_ogf_tree_fields {
    float transform[16];
    float scale[5],bias[5];
};
struct xr_ogf_lod_vertex_fields {
    float position[3],uv[2];
    unsigned color;
    unsigned char sun;
};
struct xr_ogf_lod_fields {
    xr_ogf_lod_vertex_fields vertices[32];
};

inline bool xr_ogf_decode_tree_le(const unsigned char* bytes,unsigned size,
    xr_ogf_tree_fields* output)
{
    if(!bytes||!output||size!=104)return false;
    xr_ogf_tree_fields fields;
    for(unsigned i=0;i<16;++i)
        if(!xr_ogf_finite_float_le(bytes+i*4,fields.transform[i]))return false;
    for(unsigned i=0;i<5;++i)
        if(!xr_ogf_finite_float_le(bytes+64+i*4,fields.scale[i])||
           !xr_ogf_finite_float_le(bytes+84+i*4,fields.bias[i]))return false;
    *output=fields;return true;
}
inline bool xr_ogf_decode_lod_le(const unsigned char* bytes,unsigned size,
    xr_ogf_lod_fields* output)
{
    if(!bytes||!output||size!=896)return false;
    xr_ogf_lod_fields fields;memset(&fields,0,sizeof(fields));
    for(unsigned i=0;i<32;++i){
        const unsigned char* record=bytes+i*28;
        xr_ogf_lod_vertex_fields& v=fields.vertices[i];
        for(unsigned j=0;j<3;++j)
            if(!xr_ogf_finite_float_le(record+j*4,v.position[j]))return false;
        for(unsigned j=0;j<2;++j)
            if(!xr_ogf_finite_float_le(record+12+j*4,v.uv[j]))return false;
        v.color=xr_read_le32(record+20);v.sun=record[24];
        // Windows record bytes25..27 are padding, including nonzero padding.
    }
    *output=fields;return true;
}
inline bool xr_ogf_decode_swi_reference_le(const unsigned char* bytes,unsigned size,
    unsigned* output)
{
    if(!bytes||!output||size!=4)return false;
    *output=xr_read_le32(bytes);return true;
}
inline bool xr_ogf_tree_window_valid(unsigned offset,unsigned triangles,unsigned vertices,
    unsigned mesh_vertices,unsigned mesh_indices,const unsigned char* indices,unsigned size)
{
    if(!indices||!mesh_vertices||!mesh_indices||!vertices||vertices>mesh_vertices||
       size%2||size/2!=mesh_indices||offset>mesh_indices||
       triangles>(mesh_indices-offset)/3)return false;
    for(unsigned i=0;i<triangles*3;++i)
        if(xr_read_le16(indices+(offset+i)*2)>=vertices)return false;
    return true;
}
template<typename reader_type>
inline bool xr_ogf_read_tree_le(reader_type& reader,xr_ogf_tree_fields* output)
{
    if(!output)return false;
    const unsigned position=reader.tell();reader_type* chunk=reader.open_chunk(12);
    const bool good=chunk&&xr_ogf_decode_tree_le(
        static_cast<const unsigned char*>(chunk->pointer()),chunk->length(),output);
    if(chunk)chunk->close();reader.seek(position);return good;
}
template<typename reader_type>
inline bool xr_ogf_read_lod_le(reader_type& reader,xr_ogf_lod_fields* output)
{
    if(!output)return false;
    const unsigned position=reader.tell();reader_type* chunk=reader.open_chunk(11);
    const bool good=chunk&&xr_ogf_decode_lod_le(
        static_cast<const unsigned char*>(chunk->pointer()),chunk->length(),output);
    if(chunk)chunk->close();reader.seek(position);return good;
}
template<typename reader_type>
inline bool xr_ogf_read_swi_reference_le(reader_type& reader,unsigned* output)
{
    if(!output)return false;
    const unsigned position=reader.tell();reader_type* chunk=reader.open_chunk(20);
    const bool good=chunk&&xr_ogf_decode_swi_reference_le(
        static_cast<const unsigned char*>(chunk->pointer()),chunk->length(),output);
    if(chunk)chunk->close();reader.seek(position);return good;
}

#endif
