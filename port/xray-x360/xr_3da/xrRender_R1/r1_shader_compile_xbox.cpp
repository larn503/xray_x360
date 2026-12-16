#include "../stdafx.h"
#pragma hdrstop

#ifdef _XBOX
#include "../../xbox360/runtime/render/atp-visual-load.h"
#endif
#ifdef _XBOX
#include "r1_shader_compile_xbox.h"

unsigned xr_r1_build_shader_macros_xbox(const D3DXMACRO* inherited,
    bool force_skin_color, int skinning, D3DXMACRO* output,
    unsigned capacity)
{
    if (!output || capacity < 3) return 0;
    unsigned count = 0;
    if (inherited) {
        while (inherited[count].Name) {
            // Reserve space for SKIN_COLOR, one skinning mode and the terminator.
            if (count + 3 >= capacity) return 0;
            output[count] = inherited[count];
            ++count;
        }
    }
    if (force_skin_color) {
        output[count].Name = "SKIN_COLOR";
        output[count].Definition = "1";
        ++count;
    }
    const char* skin = skinning < 0 ? "SKIN_NONE" :
        skinning == 0 ? "SKIN_0" :
        skinning == 1 ? "SKIN_1" :
        skinning == 2 ? "SKIN_2" : NULL;
    if (skin) {
        output[count].Name = skin;
        output[count].Definition = "1";
        ++count;
    }
    output[count].Name = NULL;
    output[count].Definition = NULL;
    return count + 1;
}

HRESULT xr_r1_shader_compile_xbox(bool force_skin_color, int skinning,
    LPCSTR source, UINT source_size, const D3DXMACRO* inherited,
    ID3DXInclude* include, LPCSTR entry, LPCSTR target, DWORD flags,
    ID3DXBuffer** shader, ID3DXBuffer** errors,
    ID3DXConstantTable** constants)
{
    D3DXMACRO defines[128];
    if (!xr_r1_build_shader_macros_xbox(inherited, force_skin_color,
        skinning, defines, 128)) return E_INVALIDARG;
#ifdef D3DXSHADER_USE_LEGACY_D3DX9_31_DLL
    flags |= D3DXSHADER_USE_LEGACY_D3DX9_31_DLL;
#endif
    atp_visual::Scope compile_cost(atp_visual::ShaderCompile);
    return D3DXCompileShader(source, source_size, defines, include,
        entry, target, flags, shader, errors, constants);
}
#endif
