#pragma once

#ifdef _XBOX
#include <d3dx9.h>
#include "r_constants.h"

HRESULT xr_r1_create_vs_xbox(IDirect3DDevice9* device, ID3DXBuffer* code,
    ID3DXConstantTable* metadata, IDirect3DVertexShader9** shader,
    R_constant_table* constants);
HRESULT xr_r1_create_ps_xbox(IDirect3DDevice9* device, ID3DXBuffer* code,
    ID3DXConstantTable* metadata, IDirect3DPixelShader9** shader,
    R_constant_table* constants);
#endif
