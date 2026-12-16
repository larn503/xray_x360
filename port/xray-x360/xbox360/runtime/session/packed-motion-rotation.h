#pragma once

// Native Xbox storage. Key quantization stays identical to the authored track.
namespace packed_motion_rotation {

extern "C" bool xr_packed_motion_enabled;
extern "C" bool xr_packed_motion_verify;
extern "C" bool xr_packed_motion_measure;
extern "C" volatile LONG xr_packed_motion_read;

enum { xyz_lanes=4, header_words=3, padding_words=2 };

IC u32 key_count(const CMotion& motion)
{
    return motion.test_flag(flRKeyAbsent)?1:motion.get_count();
}

IC bool is_packed(const CMotion& motion)
{
    return xr_packed_motion_enabled && motion._keysR._get()->dwLength!=key_count(motion)*sizeof(CKeyQR);
}

IC CKeyQR decode(const u32* words,u32 key)
{
    const u32 widths=words[2];
    const u32 stride=(widths>>20)&63;
    const u32 offset=key*stride;
    const u32 shift=offset&31;
    const u32* data=words+header_words+offset/32;
    u64 value=(u64(data[0])|(u64(data[1])<<32))>>shift;
    if (shift+stride>64) value|=u64(data[2])<<(64-shift);

    const u32 w0=widths&31, w1=(widths>>5)&31, w2=(widths>>10)&31, w3=(widths>>15)&31;
    CKeyQR result;
    result.x=s16(words[0])+int(value&((1u<<w0)-1)); value>>=w0;
    result.y=s16(words[0]>>16)+int(value&((1u<<w1)-1)); value>>=w1;
    result.z=s16(words[1])+int(value&((1u<<w2)-1)); value>>=w2;
    result.w=s16(words[1]>>16)+int(value&((1u<<w3)-1));
    return result;
}

IC const u32* words(const CMotion& motion)
{
    return reinterpret_cast<const u32*>(motion._keysR._get()->value);
}

inline bool encode(const CKeyQR* keys,u32 count,xr_vector<u32>& scratch)
{
    if (count<8) return false;
    int lo[xyz_lanes]={keys[0].x,keys[0].y,keys[0].z,keys[0].w};
    int hi[xyz_lanes]={keys[0].x,keys[0].y,keys[0].z,keys[0].w};
    for (u32 i=1;i<count;++i) {
        const int values[xyz_lanes]={keys[i].x,keys[i].y,keys[i].z,keys[i].w};
        for (u32 lane=0;lane<xyz_lanes;++lane) {
            lo[lane]=_min(lo[lane],values[lane]);
            hi[lane]=_max(hi[lane],values[lane]);
        }
    }
    u32 offsets[xyz_lanes];
    u32 widths=0,stride=0;
    for (u32 lane=0;lane<xyz_lanes;++lane) {
        u32 width=0;
        for (u32 range=u32(hi[lane]-lo[lane]);range;range>>=1) ++width;
        offsets[lane]=stride;
        widths|=width<<(5*lane);
        stride+=width;
    }
    if (stride>48) return false;
    const u32 words_used=header_words+(count*stride+31)/32+padding_words;
    const u32 rounded=(words_used+1)&~1u;
    if (rounded*4>count*6) return false;
    scratch.assign(rounded,0);
    scratch[0]=u16(lo[0])|(u32(u16(lo[1]))<<16);
    scratch[1]=u16(lo[2])|(u32(u16(lo[3]))<<16);
    scratch[2]=widths|(stride<<20);
    for (u32 i=0;i<count;++i) {
        const int values[xyz_lanes]={keys[i].x,keys[i].y,keys[i].z,keys[i].w};
        u64 value=0;
        for (u32 lane=0;lane<xyz_lanes;++lane)
            value|=u64(values[lane]-lo[lane])<<offsets[lane];
        const u32 offset=i*stride;
        const u32 shift=offset&31;
        u32* dest=&scratch[header_words+offset/32];
        dest[0]|=u32(value<<shift);
        dest[1]|=u32(value>>(32-shift));
        if (shift+stride>64) dest[2]|=u32(value>>(64-shift));
    }
    return true;
}

} // namespace packed_motion_rotation
