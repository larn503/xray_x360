#ifndef XR_SESSION_SPAWN_CLASS_H
#define XR_SESSION_SPAWN_CLASS_H

#include "../../xrCore/xr_le_reader.h"
#include "../../xrNetServer/NET_SpawnEnvelope.h"
#include "xrServer_Objects_ALife_All.h"
#include "xrMessages.h"
#include "clsid_game.h"

namespace xr_spawn {

// All strings in the three v118 STATE readers pass through shared_str.
inline bool class_string(cursor& input)
{
    u32 bytes = 0;
    return input.string(4096 - sizeof(str_value) - 1, bytes) != NULL;
}

inline bool restriction_list(cursor& input)
{
    const u8* field = input.take(sizeof(u32));
    if (!field)
        return false;
    const u32 count = xr_read_le32(field);
    return count <= (input.size - input.at) / sizeof(u16) && input.take(count * sizeof(u16));
}

inline bool actor_state(cursor& input, LPCSTR& reason)
{
    if (!input.take(3 + 4) || !restriction_list(input) || !restriction_list(input) ||
        !input.take(2 + 8))
        return invalid(reason, "actor_creature_state");

    if (!input.take(4) || !class_string(input) || !input.take(4) ||
        !class_string(input) || !input.take(3 * 4) || !class_string(input))
        return invalid(reason, "actor_trader_state");

    if (!class_string(input))
        return invalid(reason, "actor_skeleton_animation");
    const u8* skeleton = input.take(1 + 2);
    if (!skeleton)
        return invalid(reason, "actor_skeleton_header");
    if (skeleton[0] & CSE_PHSkeleton::flSavedData) {
        // Mask, root, min/max and number of compressed bone states.
        if (!input.take(8 + 2 + 2 * 12))
            return invalid(reason, "actor_bone_bounds");
        const u8* count = input.take(2);
        if (!count || !input.take(u32(le16(count)) * 8))
            return invalid(reason, "actor_bone_states");
    }
    if (!input.take(2))
        return invalid(reason, "actor_holder");
    return true;
}

inline bool actor_update(cursor& input, LPCSTR& reason)
{
    // Creature update, followed by actor movement, two packed directions, radiation and weapon.
    if (!input.take(40 + 2 + 2 * 6 + 4 + 1))
        return invalid(reason, "actor_movement_update");
    const u8* field = input.take(2);
    if (!field)
        return invalid(reason, "actor_physics_count");
    const u16 count = le16(field);
    if (count == 1 && !input.take(1 + 5 * 12 + 4 * 4))
        return invalid(reason, "actor_live_physics");
    if (count > 1) {
        const u8* bone_size = input.take(1);
        if (!bone_size)
            return invalid(reason, "actor_body_size");
        const u32 bytes = 24 + u32(*bone_size) * count;
        if (bytes > sizeof(((CSE_ALifeCreatureActor*)0)->m_DeadBodyData) || !input.take(bytes))
            return invalid(reason, "actor_body_data");
    }
    return true;
}

inline bool item_update(cursor& input, LPCSTR& reason)
{
    const u8* value = input.take(1);
    if (!value)
        return invalid(reason, "item_physics_header");
    if (*value == 0)
        return true;
    // Use the same native bitfield layout as CSE_ALifeInventoryItem::UPDATE_Read.
    CSE_ALifeInventoryItem::mask_num_items header;
    header.common = *value;
    u32 bytes = 12 + 4;
    if (!(header.mask & CSE_ALifeInventoryItem::inventory_item_angular_null))
        bytes += 3;
    if (!(header.mask & CSE_ALifeInventoryItem::inventory_item_linear_null))
        bytes += 3;
    return input.take(bytes) || invalid(reason, "item_physics_update");
}

// The caller has authenticated this v118 envelope and its extent against the packet.
inline bool validate_class118(const u8* data, const envelope& message, CLASS_ID id, LPCSTR& reason)
{
    if (id != CLSID_OBJECT_ACTOR && id != CLSID_IITEM_BOLT && id != CLSID_DEVICE_PDA)
        return true;

    cursor state(data + message.state_offset + 2, message.state_bytes - 2);
    if (!state.take(18) || !class_string(state) || !state.take(8) ||
        !class_string(state) || !state.take(1))
        return invalid(reason, "object_visual_state");
    if (id == CLSID_OBJECT_ACTOR) {
        if (!actor_state(state, reason))
            return false;
    } else {
        if (!state.take(4))
            return invalid(reason, "item_condition");
        if (id == CLSID_DEVICE_PDA && (!state.take(2) || !class_string(state) || !class_string(state)))
            return invalid(reason, "pda_owner_state");
    }
    if (state.at != state.size)
        return invalid(reason, "class_state_extent");

    cursor update(data + message.state_offset + message.state_bytes, message.trailing_bytes);
    if (message.flags & M_SPAWN_UPDATE) {
        const bool ok = id == CLSID_OBJECT_ACTOR ? actor_update(update, reason) : item_update(update, reason);
        if (!ok)
            return false;
    }
    return update.at == update.size || invalid(reason, "class_update_extent");
}
}
#endif
