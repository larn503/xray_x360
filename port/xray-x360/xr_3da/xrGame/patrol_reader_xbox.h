#pragma once
#ifdef _XBOX
namespace XrPatrol {
struct PathView {
    const u8 *name,*points,*links;
    u32 name_bytes,point_bytes,link_bytes,point_count,edge_count;
};
struct Counts {u32 paths,points,edges;};
u16 half(const u8* data);
u32 word(const u8* data);
float real(const u8* data);
bool validate_path(const void* data,u32 bytes,PathView& result,LPCSTR& error);
bool validate(const void* data,u32 bytes,Counts& result,LPCSTR& error);
bool validate(IReader& reader,Counts& result,LPCSTR& error);
bool read_point(IReader& reader,Fvector& position,u32& flags,shared_str& name,LPCSTR& error);
}
#endif
