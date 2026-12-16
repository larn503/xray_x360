#pragma once
#ifdef _XBOX
#include "r1_ff_vertex.h"
struct resptrcode_geom;

// Layout is an engine semantic, never a synthetic SDK FVF value.
bool xr_r1_create_ff_geometry_xbox(resptrcode_geom& target,unsigned layout,
    IDirect3DVertexBuffer9* vertices,IDirect3DIndexBuffer9* indices);
#endif
