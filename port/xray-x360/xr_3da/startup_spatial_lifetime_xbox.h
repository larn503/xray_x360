#ifndef XR_STARTUP_SPATIAL_LIFETIME_XBOX_H
#define XR_STARTUP_SPATIAL_LIFETIME_XBOX_H
#ifdef _XBOX
#include "ISpatial.h"
#include <typeinfo>
namespace XrStartupSpatialLifetime {
inline void node(const char* stage,const char* space,ISpatial_NODE* current,
    unsigned depth,unsigned& nodes,unsigned& samples,bool& truncated)
{
    if(!current)return;
    if(depth>=64 || nodes>=4096){truncated=true;return;}
    ++nodes;
    unsigned item_index=0;
    for(;item_index<current->items.size() && samples<16;++item_index){
        ++samples;
        ISpatial* item=current->items[item_index];
        if(!item){Msg("XBOX_SPATIAL_OWNER stage=%s space=%s null_item=1",stage,space);continue;}
        Msg("XBOX_SPATIAL_OWNER stage=%s space=%s type=%s flags=%08x position=%f,%f,%f radius=%f",
            stage,space,typeid(*item).raw_name(),item->spatial.type,item->spatial.sphere.P.x,
            item->spatial.sphere.P.y,item->spatial.sphere.P.z,item->spatial.sphere.R);
    }
    if(item_index<current->items.size())truncated=true;
    for(unsigned i=0;i<8;++i)node(stage,space,current->children[i],depth+1,nodes,samples,truncated);
}
inline void snapshot(const char* stage)
{
    ISpatial_DB* spaces[2]={g_SpatialSpace,g_SpatialSpacePhysic};const char* names[2]={"render","physics"};
    for(unsigned i=0;i<2;++i){
        ISpatial_DB* db=spaces[i];unsigned nodes=0,samples=0;bool truncated=false;
        if(db && db->stat_objects)node(stage,names[i],db->m_root,0,nodes,samples,truncated);
        Msg("XBOX_SPATIAL_LIFETIME stage=%s space=%s exists=%u objects=%u nodes=%u sampled=%u walked=%u truncated=%u",
            stage,names[i],db?1u:0u,db?db->stat_objects:0u,db?db->stat_nodes:0u,samples,nodes,truncated?1u:0u);
    }
}
}
#endif
#endif
