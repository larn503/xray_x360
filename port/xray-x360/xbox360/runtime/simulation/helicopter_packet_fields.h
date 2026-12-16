#pragma once

// These fields were written with NET_Packet's typed operators. The other
// helicopter fields and raw save_data blocks still use the original reader.
class xr_helicopter_packet_fields {
    IReader& source;

    template<class T> T read()
    {
        u8 bytes[sizeof(T)];
        source.r(bytes,sizeof(bytes));
        T value;
        xr_packet_xbox::decode_value(value,bytes);
        return value;
    }

public:
    explicit xr_helicopter_packet_fields(IReader& reader) : source(reader) {}

    s16 r_s16() { return read<s16>(); }
    s32 r_s32() { return read<s32>(); }
    u32 r_u32() { return read<u32>(); }
    float r_float() { return read<float>(); }

    void r_fvector3(Fvector& result)
    {
        result.x=r_float();
        result.y=r_float();
        result.z=r_float();
    }
};
