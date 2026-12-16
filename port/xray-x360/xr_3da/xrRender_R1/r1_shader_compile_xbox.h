#pragma once

#ifdef _XBOX
#include <d3dx9.h>

// Returns the number of entries including the terminating null macro, or
// zero when the supplied list cannot fit.
unsigned xr_r1_build_shader_macros_xbox(const D3DXMACRO* inherited,
    bool force_skin_color, int skinning, D3DXMACRO* output,
    unsigned capacity);

HRESULT xr_r1_shader_compile_xbox(bool force_skin_color, int skinning,
    LPCSTR source, UINT source_size, const D3DXMACRO* inherited,
    ID3DXInclude* include, LPCSTR entry, LPCSTR target, DWORD flags,
    ID3DXBuffer** shader, ID3DXBuffer** errors,
    ID3DXConstantTable** constants);
#endif
