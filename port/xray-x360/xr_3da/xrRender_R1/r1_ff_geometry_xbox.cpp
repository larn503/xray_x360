#include "../stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "../ResourceManager.h"
#include "r1_ff_geometry_xbox.h"

bool xr_r1_create_ff_geometry_xbox(resptrcode_geom& target,unsigned layout,
    IDirect3DVertexBuffer9* vertices,IDirect3DIndexBuffer9* indices)
{
    const unsigned sizes[5]={sizeof(FVF::TL0uv),sizeof(FVF::TL),
        sizeof(FVF::TL2uv),sizeof(FVF::TL4uv),sizeof(FVF::LIT)};
    D3DVERTEXELEMENT9 elements[7];unsigned count=0,stride=0;
    if(layout>=5||!xr_r1_ff_layout_declaration(layout,elements,7,&count,&stride)||stride!=sizes[layout]){
        Msg("! R1_FF_GEOMETRY reason=layout layout=%u count=%u stride=%u",layout,count,stride);return false;
    }
    return target.create_xbox(elements,count,stride,
        layout==xr_r1_ff_lit?xr_r1_ff_vertex::object_position:xr_r1_ff_vertex::screen_rhw,
        vertices,indices);
}
#endif
