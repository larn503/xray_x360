#ifndef XR_NET_PACKET_XBOX_CODEC_H
#define XR_NET_PACKET_XBOX_CODEC_H
// Canonical PC packet byte order, independent of native PPC alignment/endian.
// Only typed payloads use these helpers; opaque raw buffers remain unchanged.
namespace xr_packet_xbox {
    inline void encode(u8* bytes,u64 value,u32 count)
    {
        for(u32 i=0;i<count;++i)bytes[i]=u8((value>>(i*8))&0xffu);
    }
    inline u64 decode(const u8* bytes,u32 count)
    {
        u64 value=0;for(u32 i=0;i<count;++i)value|=u64(bytes[i])<<(i*8);return value;
    }
    template<class T> inline void encode_value(u8* bytes,const T& value)
    {
        // Match the source object's bits, including signed values/IEEE floats.
        if(sizeof(T)==8){u64 bits;CopyMemory(&bits,&value,8);encode(bytes,bits,8);}
        else if(sizeof(T)==4){u32 bits;CopyMemory(&bits,&value,4);encode(bytes,bits,4);}
        else {u16 bits;CopyMemory(&bits,&value,2);encode(bytes,bits,2);}
    }
    template<class T> inline void decode_value(T& value,const u8* bytes)
    {
        if(sizeof(T)==8){u64 bits=decode(bytes,8);CopyMemory(&value,&bits,8);}
        else if(sizeof(T)==4){u32 bits=u32(decode(bytes,4));CopyMemory(&value,&bits,4);}
        else {u16 bits=u16(decode(bytes,2));CopyMemory(&value,&bits,2);}
    }
}
#endif
