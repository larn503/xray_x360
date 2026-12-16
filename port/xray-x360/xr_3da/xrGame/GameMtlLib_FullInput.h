#ifndef GAME_MTL_FULL_INPUT_H
#define GAME_MTL_FULL_INPUT_H
#include "GameMtlLib_PhysicsInput.h"

// Read-only preflight of fields consumed by the genuine full-game loaders.
// No materials, sound voices, shaders or particle resources are constructed here.
namespace xr_full_material_input {
    using xr_physics_material_input::span;
    using xr_physics_material_input::table;
    struct counts {
        u32 materials, pairs, pair_metadata_fnv1a;
        counts():materials(0),pairs(0),pair_metadata_fnv1a(2166136261u){}
    };

    // Match xr_trims.cpp::_GetItemCount, including its consecutive/trailing
    // comma semantics. Check RAW item length: _CopyVal copies before trimming.
    inline const char* list(const span& input,u32& offset,u32 capacity)
    {
        if(!input.data||offset>=input.size)return "material_effect_string";
        const u8* first=input.data+offset;
        const u8* end=static_cast<const u8*>(memchr(first,0,input.size-offset));
        if(!end)return "material_effect_string";
        offset=static_cast<u32>(end-input.data)+1;
        u32 count=0;
        if(first!=end) {
            const u8* cursor=first;
            const u8* last=first;
            while(cursor<end) {
                const u8* comma=static_cast<const u8*>(memchr(cursor,',',end-cursor));
                if(!comma)break;
                cursor=comma+1;last=cursor;
                if(++count>4)return "material_effect_count";
                if(cursor<end&&*cursor==',')break;
            }
            if(last<end)++count;
        }
        if(count>4)return "material_effect_count";
        const u8* item=first;
        for(u32 i=0;i<count;++i) {
            const u8* comma=static_cast<const u8*>(memchr(item,',',end-item));
            const u8* stop=comma?comma:end;
            if(static_cast<u32>(stop-item)>=capacity)return "material_effect_item_length";
            if(comma)item=comma+1;
        }
        return NULL;
    }

    inline bool material_id(const span& materials,u32 wanted)
    {
        // The enclosing material records have already passed structural checks.
        // Search the serialized IDs in original order, as GetMaterialItByID does.
        for(u32 at=0;at<materials.size;) {
            xr_chunk_header header;
            if(!xr_decode_chunk_header(materials.data+at,materials.size-at,&header))return false;
            span properties[7];
            if(table(materials.data+at+8,header.size,properties,7))return false;
            if(xr_read_le32(properties[0].data)==wanted)return true;
            at+=8+header.size;
        }
        return false;
    }

    inline const char* validate(const u8* data,u32 size,counts& output)
    {
        if(!data)return "material_input_pointer";
        counts result;
        const char* error=xr_physics_material_input::validate(data,size,result.materials);
        if(error)return error;
        if(!result.materials)return "material_table_empty";
        // Index calculations are signed int; allocation bytes must fit u32.
        const u64 cells=u64(result.materials)*result.materials;
        if(cells>0x7fffffffu||cells*4>0xffffffffu)return "material_pair_table_capacity";
        span root[4];error=table(data,size,root,4);
        if(error)return error;
        if(root[3].data)for(u32 at=0;at<root[3].size;) {
            xr_chunk_header header;
            if(!xr_decode_chunk_header(root[3].data+at,root[3].size-at,&header))return "material_pair_bounds";
            span properties[6];error=table(root[3].data+at+8,header.size,properties,6);
            if(error)return error;
            if(properties[1].data||properties[4].data)return "material_pair_unknown_chunk";
            if(!properties[0].data||properties[0].size!=20)return "material_pair_fields";
            if(!material_id(root[2],xr_read_le32(properties[0].data))||
               !material_id(root[2],xr_read_le32(properties[0].data+4)))return "material_pair_endpoint";
            // ID_parent/OwnProps are opaque to this runtime load path. Preserve
            // all bits; do not impose editor inheritance or uniqueness rules.
            for(u32 i=8;i<20;++i) {
                result.pair_metadata_fnv1a^=properties[0].data[i];
                result.pair_metadata_fnv1a*=16777619u;
            }
            u32 offset=0;error=list(properties[2],offset,128);
            if(error)return error;
            offset=0;error=list(properties[3],offset,128);
            if(error)return error;
            offset=0;error=list(properties[5],offset,128);
            if(!error)error=list(properties[5],offset,256);
            if(!error)error=list(properties[5],offset,256);
            if(error)return error;
            ++result.pairs;
            at+=8+header.size;
        }
        output=result; // Failure never publishes partially validated counts.
        return NULL;
    }
}
#endif
