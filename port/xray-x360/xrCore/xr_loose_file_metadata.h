#pragma once
#include <io.h>
#include <string.h>
#include "xr_archive_file_region.h"

struct xr_loose_file_metadata {
    unsigned int size;
    unsigned int modified;
};

// Match the locator scanner's size/time convention. Never commit partial data.
inline bool xr_query_loose_file_metadata(const char* path,xr_loose_file_metadata& output)
{
    if(!path || !*path || strchr(path,'*') || strchr(path,'?'))return false;
    unsigned int actual_size=0;
    if(!xr_get_bounded_file_size(path,0xfffffffeu,&actual_size))return false;
    _finddata_t found;memset(&found,0,sizeof(found));
    const intptr_t handle=_findfirst(path,&found);
    if(handle==-1)return false;
    const bool ordinary=(found.attrib&_A_SUBDIR)==0;
    const int closed=_findclose(handle);
    if(!ordinary || closed!=0)return false;
    xr_loose_file_metadata pending;
    pending.size=actual_size;
    pending.modified=static_cast<unsigned int>(found.time_write);
    output=pending;return true;
}
