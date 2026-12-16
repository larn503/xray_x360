#pragma once
#include "level_index_binding_xbox.h"
// Standalone scene targets use resident buffers. The preview renderer installs
// these callbacks only while an on-demand level stream is open.
struct xr_level_vertex_binding {
    unsigned (*source_bytes)(IDirect3DVertexBuffer9*,unsigned);
    bool (*resolve)(SGeometry*,u32,u32,u32&,SGeometry*&,IDirect3DIndexBuffer9*,u32);
};
__declspec(selectany) xr_level_vertex_binding xr_level_vertices_xbox = {0,0};

inline bool xr_set_level_geometry_xbox(ref_geom& geom,u32 first,u32 count,u32& base,
    u32 firstIndex,u32 indices,u32& indexBase)
{
    base=first;
    SGeometry* binding = &*geom;
    IDirect3DIndexBuffer9* ib = binding->ib;
    u32 indexBank = 0;
    indexBase = firstIndex;
    if (xr_level_indices_xbox.resolve &&
        !xr_level_indices_xbox.resolve(ib,firstIndex,indices,indexBase,indexBank))
        return false;
    if (xr_level_vertices_xbox.resolve &&
        !xr_level_vertices_xbox.resolve(&*geom,first,count,base,binding,ib,indexBank))
        return false;
    RCache.set_Geometry(binding);
    if (binding->ib != ib) RCache.set_Indices(ib);
    return true;
}
