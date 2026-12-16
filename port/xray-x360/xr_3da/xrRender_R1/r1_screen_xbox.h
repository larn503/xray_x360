#pragma once

#ifdef _XBOX
#include <d3dx9.h>

bool xr_r1_screen_position_xbox(float x, float y, float z, float rhw,
    unsigned width, unsigned height, float* output);
void xr_r1_screen_declaration_xbox(D3DVERTEXELEMENT9 (&elements)[7]);
LPCSTR xr_r1_screen_vertex_name_xbox();
LPCSTR xr_r1_rhw_screen_vertex_name_xbox();
bool xr_r1_is_rhw_screen_vertex_xbox(LPCSTR name);
bool xr_r1_is_screen_vertex_xbox(LPCSTR name);
bool xr_r1_is_screen_pass_xbox(LPCSTR vertex, LPCSTR pixel);
HRESULT xr_r1_compile_screen_vertex_xbox(ID3DXBuffer** code, ID3DXBuffer** errors);
HRESULT xr_r1_compile_rhw_screen_vertex_xbox(ID3DXBuffer** code, ID3DXBuffer** errors,
    ID3DXConstantTable** constants);
#endif
