#pragma once
#include <xgraphics.h>

namespace xr_terrain_upload {
    enum { extent = 2048, blocks = extent/4, band_rows = 4 };

    inline unsigned le32(const BYTE* p)
    {
        return unsigned(p[0]) | (unsigned(p[1])<<8) | (unsigned(p[2])<<16) | (unsigned(p[3])<<24);
    }

    // Only the shipped, single-level, plain 2D DXT layout enters this path.
    inline unsigned block_size(const BYTE* h, unsigned length)
    {
        if (memcmp(h,"DDS ",4) || le32(h+4)!=124 || le32(h+76)!=32 ||
            le32(h+8)!=0x81007 || le32(h+12)!=extent || le32(h+16)!=extent ||
            le32(h+24) || le32(h+28)>1 || le32(h+80)!=4 ||
            le32(h+108)!=0x1000 || le32(h+112)) return 0;
        const unsigned size = !memcmp(h+84,"DXT1",4) ? 8 : !memcmp(h+84,"DXT5",4) ? 16 : 0;
        return size && length==128+blocks*blocks*size && le32(h+20)==length-128 ? size : 0;
    }

    inline void tile_band(void* texture, unsigned y, const BYTE* file_bytes, unsigned size)
    {
        // The Xenos DXT1 and DXT5 formats use byte swapping within 16-bit words.
        for (unsigned row=0; row<band_rows; ++row) {
            for (unsigned x=0; x<blocks; ++x) {
                const unsigned index=XGAddress2DTiledOffset(x,y+row,blocks,size);
                BYTE* dest=static_cast<BYTE*>(texture)+index*size;
                for (unsigned i=0; i<size; i+=2) {
                    dest[i]=file_bytes[i+1];
                    dest[i+1]=file_bytes[i];
                }
                file_bytes+=size;
            }
        }
    }
}
