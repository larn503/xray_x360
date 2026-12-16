#pragma once

#ifdef _XBOX
#include "../../xrNetServer/NET_Packet_xbox.h"

// Match typed NET_Packet writes while consuming the common client-data cursor.
class NpcMemoryReader
{
    IReader& input;

    template <class T>
    T scalar()
    {
        if (input.elapsed() < int(sizeof(T))) {
            FATAL("Truncated NPC memory in client save data");
            return T();
        }
        T value;
        xr_packet_xbox::decode_value(value, static_cast<const u8*>(input.pointer()));
        input.advance(sizeof(T));
        return value;
    }

public:
    explicit NpcMemoryReader(IReader& reader) : input(reader) {}

    u8 r_u8()
    {
        if (input.elapsed() < 1) {
            FATAL("Truncated NPC memory in client save data");
            return 0;
        }
        return input.r_u8();
    }
    u16 r_u16() { return scalar<u16>(); }
    u32 r_u32() { return scalar<u32>(); }
    float r_float() { return scalar<float>(); }
    void r_float(float& value) { value = r_float(); }
    void r_fvector3(Fvector& value)
    {
        value.x = r_float();
        value.y = r_float();
        value.z = r_float();
    }
};
#else
typedef IReader& NpcMemoryReader;
#endif
