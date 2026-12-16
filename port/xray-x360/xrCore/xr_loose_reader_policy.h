#ifndef XR_LOOSE_READER_POLICY_H
#define XR_LOOSE_READER_POLICY_H

namespace XrLooseReaderPolicy {
enum { ordinary_bytes=16u*1024u*1024u, motion_bytes=32u*1024u*1024u,
       maximum_path_bytes=1024 };

inline unsigned limit(const char* path)
{
    if(!path || !*path)return 0;
    unsigned length=0;
    while(length<maximum_path_bytes && path[length])++length;
    if(length==maximum_path_bytes)return 0;
    if(length>=4 && path[length-4]=='.' &&
       (path[length-3]=='o' || path[length-3]=='O') &&
       (path[length-2]=='m' || path[length-2]=='M') &&
       (path[length-1]=='f' || path[length-1]=='F'))return motion_bytes;
    return ordinary_bytes;
}
}
#endif
