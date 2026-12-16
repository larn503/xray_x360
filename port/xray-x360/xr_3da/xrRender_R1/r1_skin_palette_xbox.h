#ifndef XR_R1_SKIN_PALETTE_XBOX_H
#define XR_R1_SKIN_PALETTE_XBOX_H

#include <stddef.h>
#include <string.h>

// Native compiler literals share the 256 float4 vertex constant slots.
// Keep the original c22 binding and complete three-row bone matrices.
namespace XrR1SkinPalette {
enum { first_register=22, compiler_reserve=4, device_registers=256,
       rows=(device_registers-first_register-compiler_reserve)/3*3,
       bones=rows/3, maximum_include_bytes=1024*1024 };

inline unsigned hardware_bones(unsigned registers)
{
    if(registers<=first_register+compiler_reserve)return 0;
    unsigned count=(registers-first_register-compiler_reserve)/3;
    return count<unsigned(bones)?count:unsigned(bones);
}

inline bool hardware_fits(unsigned highest_bone_index,unsigned registers)
{
    return highest_bone_index<hardware_bones(registers);
}

inline const char* adapt_include(char* data,size_t length)
{
    const char declaration[]="uniform float4 \tsbones_array\t[256-22] : register(vs,c22);";
    const size_t extent_offset=sizeof("uniform float4 \tsbones_array\t")-1;
    const size_t declaration_length=sizeof(declaration)-1;
    if(!data || length>maximum_include_bytes)return "skin_include_extent";
    if(length<declaration_length)return "skin_declaration_missing";
    if(memchr(data,0,length))return "skin_include_nul";
    size_t found=length;
    for(size_t i=0;i<=length-declaration_length;++i){
        if(memcmp(data+i,declaration,declaration_length))continue;
        if(found!=length)return "skin_declaration_duplicate";
        found=i;
    }
    if(found==length)return "skin_declaration_missing";
    // No mutation before complete validation; replacement has equal width.
    memcpy(data+found+extent_offset,"[228   ]",8);
    return NULL;
}
}
#endif
