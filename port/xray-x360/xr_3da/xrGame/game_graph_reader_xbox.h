#pragma once
#ifdef _XBOX
namespace XrGameGraph {
struct LevelView { const char* name;const char* section;const u8* offset;const u8* guid;u8 id; };
struct View {
    const u8* data;u32 header_bytes,vertices,edges,points,level_count;
    LevelView levels[256];
};
// Helpers are for ranges already checked by header()/validate(). No host casts.
inline u32 word(const u8* p){return u32(p[0])|(u32(p[1])<<8)|(u32(p[2])<<16)|(u32(p[3])<<24);}
inline u16 half(const u8* p){return u16(u32(p[0])|(u32(p[1])<<8));}
inline float real(const u8* p){u32 bits=word(p);float value;CopyMemory(&value,&bits,4);return value;}
inline Fvector vector(const u8* p){Fvector value;value.set(real(p),real(p+4),real(p+8));return value;}
bool header(const void* data,u32 bytes,View& result,LPCSTR& error);
bool validate(const void* data,u32 bytes,View& result,LPCSTR& error);
}
#endif
