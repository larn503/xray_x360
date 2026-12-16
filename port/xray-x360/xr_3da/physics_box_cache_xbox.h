#pragma once

// Node addresses can be recycled. Only the physics DB uses the table, under
// its normal query lock. A new DB lifetime also invalidates it before reuse.
volatile LONG& physics_box_tree_changed();

inline void invalidate_physics_box_tree()
{
    InterlockedExchange(&physics_box_tree_changed(), 1);
}
