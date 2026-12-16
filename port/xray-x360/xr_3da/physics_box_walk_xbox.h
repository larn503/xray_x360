#pragma once
#include "physics_box_cache_xbox.h"

namespace {
struct SpatialBoxPlan
{
    enum { capacity = 64 };
    ISpatial_NODE* nodes[capacity];
    unsigned count;
    Fvector lowerMin, upperMin, lowerMax, upperMax;

    void reset()
    {
        count = 0;
        lowerMin.set(-FLT_MAX,-FLT_MAX,-FLT_MAX);
        lowerMax = lowerMin;
        upperMin.set(FLT_MAX,FLT_MAX,FLT_MAX);
        upperMax = upperMin;
    }

    bool covers(const Fbox& q) const
    {
        for (unsigned i=0; i<3; ++i)
            if (!(q.min[i] > lowerMin[i] && q.min[i] <= upperMin[i] &&
                  q.max[i] >= lowerMax[i] && q.max[i] < upperMax[i]))
                return false;
        return true;
    }

    // Keep a separating plane for each pruned branch and all six inclusive
    // bounds for each visited node. Within these intervals the DFS is identical.
    bool visit(const Fbox& node, const Fbox& q)
    {
        for (unsigned i=0; i<3; ++i)
        {
            if (node.max[i] < q.min[i]) {
                lowerMin[i] = _max(lowerMin[i],node.max[i]);
                return false;
            }
            if (node.min[i] > q.max[i]) {
                upperMax[i] = _min(upperMax[i],node.min[i]);
                return false;
            }
        }
        for (unsigned i=0; i<3; ++i) {
            upperMin[i] = _min(upperMin[i],node.max[i]);
            lowerMax[i] = _max(lowerMax[i],node.min[i]);
        }
        return true;
    }

    template <bool first>
    bool collect(walker<first>& query, ISpatial_NODE* node, Fvector& center, float radius)
    {
        const float span = 2*radius;
        Fbox bounds;
        bounds.set(center.x-span,center.y-span,center.z-span,center.x+span,center.y+span,center.z+span);
        if (!visit(bounds,query.box)) return true;
        if (count < capacity) nodes[count++] = node;
        else count = capacity+1;
        if (query.test_items(node)) return false;
        for (unsigned i=0; i<8; ++i) {
            if (!node->children[i]) continue;
            Fvector child;
            child.mad(center,c_spatial_offset[i],radius/2);
            if (!collect(query,node->children[i],child,radius/2)) return false;
        }
        return true;
    }
};

void walk_physics_box(walker<false>& query, const Fvector* hint)
{
    enum { slots = 64 };
    static SpatialBoxPlan plans[slots];
    static bool valid[slots];
    volatile LONG& dirty = physics_box_tree_changed();
    if (dirty && InterlockedExchange(&dirty,0))
        ZeroMemory(valid,sizeof(valid));
    // A body's center usually has a stable address. The hash only chooses a
    // slot; covers() decides whether any caller can safely reuse its traversal.
    const size_t key = reinterpret_cast<size_t>(hint);
    const unsigned index = ((key >> 4) ^ (key >> 10)) & (slots-1);
    SpatialBoxPlan& plan = plans[index];
    if (valid[index] && plan.covers(query.box)) {
        for (unsigned i=0; i<plan.count; ++i) query.test_items(plan.nodes[i]);
    } else {
        plan.reset();
        plan.collect(query,query.space->m_root,query.space->m_center,query.space->m_bounds);
        valid[index] = plan.count <= SpatialBoxPlan::capacity;
    }
}
}
