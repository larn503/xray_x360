#pragma once
#include "../../xrCore/xr_le_reader.h"

struct xr_ogf_hierarchy_link_view {const unsigned char* data;unsigned count;};
inline bool xr_ogf_hierarchy_links_le(const void* raw,unsigned bytes,unsigned available,
    xr_ogf_hierarchy_link_view& output)
{
    const unsigned char* p=static_cast<const unsigned char*>(raw);
    if(!p||bytes<4||(bytes-4)%4)return false;
    const unsigned count=xr_read_le32(p);if(count!=(bytes-4)/4)return false;
    for(unsigned i=0;i<count;++i){const unsigned id=xr_read_le32(p+4+4*i);
        if(id>=available||id>0x7fffffffu)return false;}
    // Preserve ordinary engine empty lists and repeated links; no static-view policy.
    xr_ogf_hierarchy_link_view next={p+4,count};output=next;return true;
}
inline unsigned xr_ogf_hierarchy_link_id(const xr_ogf_hierarchy_link_view& view,unsigned at)
{return xr_read_le32(view.data+4*at);}
