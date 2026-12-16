#ifndef XR_R1_RESOURCE_SHADER_SERVICES_XBOX_H
#define XR_R1_RESOURCE_SHADER_SERVICES_XBOX_H

#ifdef _XBOX
#include "r1_shader_compile_xbox.h"

// The bounded static target uses the very same native compiler as CRender,
// without constructing the full game renderer just to compile a shader.
inline int xr_r1_resource_skinning_xbox()
{
#ifdef XR_R1_STATIC_SCENE
    return -1; // static geometry has no skeletal skinning
#else
    return ::Render->m_skinning;
#endif
}

inline LPCSTR xr_r1_resource_shader_path_xbox()
{
#ifdef XR_R1_STATIC_SCENE
    return "r1\\";
#else
    return ::Render->getShaderPath();
#endif
}

inline HRESULT xr_r1_compile_resource_xbox(LPCSTR name, LPCSTR source,
    UINT size, void* defines, void* include, LPCSTR entry, LPCSTR target,
    DWORD flags, ID3DXBuffer** shader, ID3DXBuffer** errors,
    ID3DXConstantTable** constants)
{
#ifdef XR_R1_STATIC_SCENE
    return xr_r1_shader_compile_xbox(false, -1, source, size,
        static_cast<const D3DXMACRO*>(defines), static_cast<ID3DXInclude*>(include),
        entry, target, flags, shader, errors, constants);
#else
    return ::Render->shader_compile(name, source, size, defines, include,
        entry, target, flags, shader, errors, constants);
#endif
}
#endif
#endif
