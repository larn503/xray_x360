#pragma once

inline const Opcode::CollisionAABB& cform_bounds(const Opcode::AABBNoLeafNode* node)
{
    return node->mAABB;
}

template<class Node>
class CFormChildren {
    Node node;
public:
    explicit CFormChildren(Node current):node(current) {}
    bool HasLeaf() const { return node->HasLeaf(); }
    bool HasLeaf2() const { return node->HasLeaf2(); }
    u32 GetPrimitive() const { return node->GetPrimitive(); }
    u32 GetPrimitive2() const { return node->GetPrimitive2(); }
    Node GetPos() const { return node->GetPos(); }
    Node GetNeg() const { return node->GetNeg(); }
};

#ifdef _XBOX
#include "OPC_PackedTree_xbox.h"
namespace cform_cache {
struct Cursor {
    const PackedTree* tree;
    const PackedTree::Node* node;
    explicit Cursor(const PackedTree* owner):tree(owner),node(owner->root()) {}
    Cursor(const PackedTree* owner,uintptr_t link):tree(owner),node(reinterpret_cast<const PackedTree::Node*>(link)) {}
};
inline const Opcode::CollisionAABB& cform_bounds(const Cursor& cursor) { return cursor.node->bounds; }
}

template<>
class CFormChildren<cform_cache::Cursor> {
    const cform_cache::PackedTree* tree;
    uintptr_t positive,negative;
public:
    explicit CFormChildren(const cform_cache::Cursor& cursor):tree(cursor.tree) {
        tree->traversal_links(cursor.node,positive,negative);
    }
    bool HasLeaf() const { return (positive&1)!=0; }
    bool HasLeaf2() const { return (negative&1)!=0; }
    u32 GetPrimitive() const { return u32(positive>>1); }
    u32 GetPrimitive2() const { return u32(negative>>1); }
    cform_cache::Cursor GetPos() const { return cform_cache::Cursor(tree,positive); }
    cform_cache::Cursor GetNeg() const { return cform_cache::Cursor(tree,negative); }
};
#endif

template<class Query>
inline void cform_walk(Query& query,const Opcode::AABBNoLeafTree& tree)
{
#ifdef _XBOX
    if (tree.GetPacked()) {
        query._stab(cform_cache::Cursor(tree.GetPacked()));
        return;
    }
#endif
    query._stab(tree.GetNodes());
}

template<class Query>
inline void cform_walk(Query& query,const Opcode::AABBNoLeafTree& tree,u32 mask)
{
#ifdef _XBOX
    if (tree.GetPacked()) {
        query._stab(cform_cache::Cursor(tree.GetPacked()),mask);
        return;
    }
#endif
    query._stab(tree.GetNodes(),mask);
}
