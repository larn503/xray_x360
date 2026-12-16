#include "r1-batch-lookup.h"

namespace r1_batch_lookup {
    struct Nodes {
        mapMatrixVS::TNode* vs;
        mapMatrixPS::TNode* ps;
        mapMatrixCS::TNode* constants;
        mapMatrixStates::TNode* state;
        mapMatrixTextures::TNode* texture;
    };

    static unsigned mode;
    static unsigned depth;
    static mapMatrix_T* cached_map;
    static Nodes cached;
    static bool sorted_valid;
    static float sorted_depth;
    static u64 totals[Fields];

    static u64 now()
    {
        LARGE_INTEGER tick;
        QueryPerformanceCounter(&tick);
        return tick.QuadPart;
    }

    extern "C" void xr_r1_batch_mode(unsigned value)
    {
        mode = value;
    }

    extern "C" void xr_r1_batch_invalidate()
    {
        cached_map = NULL;
        sorted_valid = false;
    }

    extern "C" void xr_r1_batch_scope(bool active)
    {
        if (!mode)
            return;
        xr_r1_batch_invalidate();
        if (active)
            ++depth;
        else {
            R_ASSERT(depth);
            --depth;
        }
    }

    extern "C" void xr_r1_batch_reset()
    {
        xr_r1_batch_invalidate();
        ZeroMemory(totals,sizeof(totals));
    }

    extern "C" void xr_r1_batch_sample(u64 (&out)[Fields])
    {
        CopyMemory(out,totals,sizeof(totals));
    }

#ifndef USE_RESOURCE_DEBUGGER
    // This cache never crosses the dynamic traversal or a graph consumption.
    // Every other matrix insert replaces the saved path, including when a
    // FixedMAP grows and relocates its nodes.
    static Nodes lookup(mapMatrix_T& map, SPass& pass)
    {
        const bool counted = depth != 0;
        const u64 start = counted ? now() : 0;
        const vs_type vs = pass.vs->vs;
        const ps_type ps = pass.ps->ps;
        R_constant_table* const c = pass.constants._get();
        SState* const s = pass.state._get();
        STextureList* const t = pass.T._get();
        const bool hit = counted && cached_map == &map &&
            cached.vs->key == vs && cached.ps->key == ps && cached.constants->key == c &&
            cached.state->key == s && cached.texture->key == t;
        Nodes nodes;
        if (hit && mode == 2) {
            nodes = cached;
        } else {
            nodes.vs = map.insert(vs);
            nodes.ps = nodes.vs->val.insert(ps);
            nodes.constants = nodes.ps->val.insert(c);
            nodes.state = nodes.constants->val.insert(s);
            nodes.texture = nodes.state->val.insert(t);
        }

        if (counted) {
            ++totals[MatrixCalls];
            if (hit) {
                ++totals[CacheHits];
                if (mode == 3) {
                    ++totals[Checked];
                    if (nodes.vs != cached.vs || nodes.ps != cached.ps ||
                        nodes.constants != cached.constants || nodes.state != cached.state ||
                        nodes.texture != cached.texture)
                        ++totals[Different];
                }
            }
            cached_map = &map;
            cached = nodes;
            totals[MatrixTicks] += now() - start;
        }
        return nodes;
    }
#endif

    class Sample {
        Field calls, ticks;
        u64 start;
    public:
        Sample(Field calls, Field ticks) : calls(calls), ticks(ticks), start(depth ? now() : 0) {}
        ~Sample()
        {
            if (!start)
                return;
            ++totals[calls];
            totals[ticks] += now() - start;
        }
    };

    static void count_sorted_depth(float value)
    {
        if (!depth)
            return;
        if (sorted_valid && sorted_depth == value)
            ++totals[ConsecutiveDepth];
        sorted_valid = true;
        sorted_depth = value;
    }
}
