// Positive-first collision tree. Bounds keep their original floating-point bits.
#pragma once

namespace cform_cache {
class PackedTree {
public:
    struct Node {
        Opcode::CollisionAABB bounds;
        u32 children;
    };
private:
    struct LeafPair { u32 positive, negative; };
    xr_vector<Node> nodes;
    xr_vector<LeafPair> exceptions;
    u32 id_bits, id_mask, delta_mask;
    int delta_limit;

public:
    PackedTree(): id_bits(0), id_mask(0), delta_mask(0), delta_limit(0) {}

    bool allocate(u32 triangles)
    {
        C_ASSERT(sizeof(Node)==28);
        if (triangles<2 || triangles>u32(-1)/sizeof(Node) || !nodes.empty()) return false;
        id_bits=1;
        while ((1u<<id_bits)<triangles) ++id_bits;
        id_mask=(1u<<id_bits)-1;
        delta_mask=(1u<<(30-id_bits))-1;
        delta_limit=1<<(29-id_bits);
        nodes.resize(triangles-1);
        return true;
    }

    Opcode::CollisionAABB& bounds(u32 i) { return nodes[i].bounds; }
    const Opcode::CollisionAABB& bounds(u32 i) const { return nodes[i].bounds; }
    u32 size() const { return u32(nodes.size()); }
    u32 bytes() const { return u32(nodes.capacity()*sizeof(Node)+exceptions.capacity()*sizeof(LeafPair)); }
    const Node* root() const { return &nodes[0]; }

    // Decode once, after the bounds test. The next node and both leaf links
    // can be obtained without turning the current address into an array index.
    void traversal_links(const Node* node,uintptr_t& positive,uintptr_t& negative) const
    {
        const u32 word=node->children, value=word&0x3fffffffu;
        switch (word>>30) {
        case 0:
            positive=uintptr_t(node+1);
            negative=(value&1) ? uintptr_t(value) : uintptr_t(&nodes[value>>1]);
            break;
        case 1:
            positive=(value<<1)|1;
            negative=uintptr_t(node+1);
            break;
        case 2: {
            const u32 first=value&id_mask;
            const int delta=int((value>>id_bits)^u32(delta_limit))-delta_limit;
            positive=first*2+1;
            negative=u32(int(first)+delta)*2+1;
            break;
        }
        default:
            positive=exceptions[value].positive;
            negative=exceptions[value].negative;
        }
    }

    // Links use the low bit for a primitive. The first internal child is
    // always the next node in preorder, so only its sibling needs space.
    bool set_children(u32 i, u32 positive, u32 negative)
    {
        u32& word=nodes[i].children;
        if (!(positive&1)) {
            if (positive!=(i+1)*2) return false;
            word=negative;
        } else if (!(negative&1)) {
            if (negative!=(i+1)*2) return false;
            word=(1u<<30)|(positive>>1);
        } else {
            const int delta=int(negative>>1)-int(positive>>1);
            if (delta>=-delta_limit && delta<delta_limit)
                word=(2u<<30)|((u32(delta)&delta_mask)<<id_bits)|(positive>>1);
            else {
                word=(3u<<30)|u32(exceptions.size());
                const LeafPair pair={positive,negative};
                exceptions.push_back(pair);
            }
        }
        return true;
    }

    u32 child(u32 i, bool negative) const
    {
        const u32 word=nodes[i].children, value=word&0x3fffffffu;
        switch (word>>30) {
        case 0: return negative ? value : (i+1)*2;
        case 1: return negative ? (i+1)*2 : value*2+1;
        case 2: {
            const u32 first=value&id_mask;
            const u32 encoded=value>>id_bits;
            const int delta=int(encoded^u32(delta_limit))-delta_limit;
            return (negative ? u32(int(first)+delta) : first)*2+1;
        }
        default: return negative ? exceptions[value].negative : exceptions[value].positive;
        }
    }
};
}
