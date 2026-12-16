#include "stdafx.h"
#include "ResourceManager.h"
#include "blenders/Blender.h"
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
Shader* CResourceManager::CreateStatic(LPCSTR name,LPCSTR textures)
{
    CBlender_Compile compile;
    compile.BT=_GetBlender(name);compile.bEditor=FALSE;
    _ParseList(compile.L_textures,textures);
    _ParseList(compile.L_constants,"$null");_ParseList(compile.L_matrices,"$null");
    R_ASSERT2(!compile.L_textures.empty(),"Static material requires original texture bindings");
    Shader shader;
    // Explicit static-view contract: genuine HQ/LQ level passes. Dynamic
    // point/spot/model/other elements are not requested by this scene owner.
    for (unsigned element=0;element<2;++element) {
        compile.iElement=element;
        compile.bDetail=m_textures_description.GetDetailTexture(compile.L_textures[0],compile.detail_texture,compile.detail_scaler);
        ShaderElement output;compile._cpp_Compile(&output);
        shader.E[element]=_CreateElement(output);
        R_ASSERT2(shader.E[element],"Original static material produced an empty required element");
    }
    for (unsigned i=0;i<v_shaders.size();++i) if (shader.equal(v_shaders[i])) return v_shaders[i];
    Shader* result=xr_new<Shader>(shader);result->dwFlags|=xr_resource_flagged::RF_REGISTERED;
    v_shaders.push_back(result);return result;
}
#endif
