#pragma once
#include <ppcintrinsics.h>
namespace compact_fetch {
// The first four packed words are PC float3 and D3DCOLOR. The two final
// short pairs keep their original component order within each native word.
static void from_le28(DWORD* dest,const BYTE* src,unsigned count,bool hasColor) {
    for(unsigned i=0;i<count;++i,src+=32,dest+=7) {
        dest[0]=__loadwordbytereverse(0,src);
        dest[1]=__loadwordbytereverse(4,src);
        dest[2]=__loadwordbytereverse(8,src);
        dest[3]=__loadwordbytereverse(12,src);
        dest[4]=(DWORD(src[19])<<24)|(DWORD(src[23])<<16);
        const DWORD first=__loadwordbytereverse(24,src);
        const DWORD second=__loadwordbytereverse(28,src);
        dest[5]=hasColor?first:((first<<16)|(first>>16));
        dest[6]=(second<<16)|(second>>16);
    }
}
}
