#ifndef GAME_MTL_PHYSICS_INPUT_H
#define GAME_MTL_PHYSICS_INPUT_H
#include "../../xrCore/xr_chunk_header.h"

namespace xr_physics_material_input {
    struct span {
        const u8* data;u32 size;
        span():data(NULL),size(0){}
    };
    inline const char* table(const u8* data,u32 size,span* slots,u32 count)
    {
        for(u32 at=0;at<size;) {
            xr_chunk_header h;
            if(!xr_decode_chunk_header(data+at,size-at,&h))return "material_chunk_bounds";
            if(h.raw_id&0x80000000u)return "material_compressed_chunk";
            if(h.raw_id<0x1000||h.raw_id-0x1000>=count)return "material_unknown_chunk";
            span& item=slots[h.raw_id-0x1000];
            if(item.data)return "material_duplicate_chunk";
            item.data=data+at+8;item.size=h.size;at+=8+h.size;
        }
        return NULL;
    }
    inline bool stringz(const span& s,u32 offset)
    {
        if(!s.data||offset>=s.size)return false;
        return memchr(s.data+offset,0,s.size-offset)!=NULL;
    }
    inline bool finite_fields(const span& s)
    {
        for(u32 i=0;i<s.size;i+=4)
            if((xr_read_le32(s.data+i)&0x7f800000u)==0x7f800000u)return false;
        return true;
    }
    inline const char* validate(const u8* data,u32 size,u32& records)
    {
        records=0;span root[4];const char* error=table(data,size,root,4);
        if(error)return error;
        if(root[0].size!=2||!root[0].data||xr_read_le16(root[0].data)!=1)return "material_version";
        if(root[1].size!=8||!root[1].data)return "material_autoincrement";
        if(!root[2].data||!root[2].size)return "material_table_missing";
        // Pair-effect resources are not instantiated by the physics-only API.
        // Still validate every enclosing child range rather than ignoring tails.
        if(root[3].data)for(u32 at=0;at<root[3].size;) {
            xr_chunk_header h;
            if(!xr_decode_chunk_header(root[3].data+at,root[3].size-at,&h))return "material_pair_bounds";
            if(h.raw_id&0x80000000u)return "material_pair_compressed";
            at+=8+h.size;
        }
        for(u32 at=0;at<root[2].size;) {
            xr_chunk_header h;
            if(!xr_decode_chunk_header(root[2].data+at,root[2].size-at,&h))return "material_record_bounds";
            if(h.raw_id&0x80000000u)return "material_record_compressed";
            span properties[7];error=table(root[2].data+at+8,h.size,properties,7);
            if(error)return error;
            if(!stringz(properties[0],4))return "material_name";
            if(properties[1].size!=4||!properties[1].data)return "material_flags";
            if(properties[2].size!=20||!properties[2].data)return "material_physics_size";
            if(properties[3].size!=16||!properties[3].data)return "material_factors_size";
            if(properties[4].data&&properties[4].size!=4)return "material_flotation_size";
            if(properties[5].data&&!stringz(properties[5],0))return "material_description";
            if(properties[6].data&&properties[6].size!=4)return "material_injury_size";
            for(u32 j=0;j<7;++j)if(j==2||j==3||j==4||j==6)
                if(!finite_fields(properties[j]))return "material_nonfinite";
            if(++records>0x4000)return "material_index_capacity";
            at+=8+h.size;
        }
        return NULL;
    }
}
#endif
