#pragma once

// Uses genuine NET_Packet on both platforms for independent wire verification.
namespace XrMonsterUpdates {
    typedef char require_wire_scalars[(sizeof(float) == 4 && sizeof(u32) == 4 && sizeof(u16) == 2) ? 1 : -1];
    enum { body_bytes = 52 };
    struct State {
        float health;
        u32 timestamp;
        u8 flags;
        Fvector position;
        float model, yaw, pitch, roll;
        u8 team, squad, group;
        u16 graph_first, graph_second;
        float distance_first, distance_second;
    };

    static bool finite_value(const float& value)
    {
        u32 bits = 0;
        CopyMemory(&bits, &value, sizeof(bits));
        return (bits & 0x7f800000u) != 0x7f800000u;
    }

    static bool finite_state(const State& value)
    {
        return finite_value(value.health) && finite_value(value.position.x) &&
            finite_value(value.position.y) && finite_value(value.position.z) &&
            finite_value(value.model) && finite_value(value.yaw) &&
            finite_value(value.pitch) && finite_value(value.roll) &&
            finite_value(value.distance_first) && finite_value(value.distance_second);
    }

    static bool read(NET_Packet& packet, State& output, LPCSTR& error)
    {
        error = "invalid monster update count/cursor";
        if (packet.B.count > NET_PacketSizeLimit || packet.r_pos > packet.B.count)
            return false;
        error = "monster update body must contain exactly 52 bytes";
        if (packet.B.count - packet.r_pos != body_bytes)
            return false;
        const u32 begin = packet.r_pos;
        State staged;
        ZeroMemory(&staged, sizeof(staged));
        packet.r_float(staged.health);
        packet.r_u32(staged.timestamp);
        packet.r_u8(staged.flags);
        packet.r_vec3(staged.position);
        packet.r_float(staged.model);
        packet.r_float(staged.yaw);
        packet.r_float(staged.pitch);
        packet.r_float(staged.roll);
        packet.r_u8(staged.team);
        packet.r_u8(staged.squad);
        packet.r_u8(staged.group);
        packet.r_u16(staged.graph_first);
        packet.r_u16(staged.graph_second);
        packet.r_float(staged.distance_first);
        packet.r_float(staged.distance_second);
        if (!finite_state(staged)) {
            packet.r_pos = begin;
            error = "nonfinite monster update field";
            return false;
        }
        output = staged;
        error = NULL;
        return true;
    }

    static bool write(NET_Packet& packet, const State& value, LPCSTR& error)
    {
        error = "invalid monster update write capacity";
        // NET_Packet intentionally keeps the written count strictly below its limit.
        if (packet.B.count >= NET_PacketSizeLimit ||
            body_bytes >= NET_PacketSizeLimit - packet.B.count)
            return false;
        error = "nonfinite monster update field";
        if (!finite_state(value))
            return false;
        packet.w_float(value.health);
        packet.w_u32(value.timestamp);
        packet.w_u8(value.flags);
        packet.w_vec3(value.position);
        packet.w_float(value.model);
        packet.w_float(value.yaw);
        packet.w_float(value.pitch);
        packet.w_float(value.roll);
        packet.w_u8(value.team);
        packet.w_u8(value.squad);
        packet.w_u8(value.group);
        packet.w_u16(value.graph_first);
        packet.w_u16(value.graph_second);
        packet.w_float(value.distance_first);
        packet.w_float(value.distance_second);
        error = NULL;
        return true;
    }
}
