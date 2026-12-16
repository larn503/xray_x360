#include "../stdafx.h"
#include "../blenders/Blender.h"
#include "static_material_xbox.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
class xrR1StaticMaterial : public IBlender {
public:
    xrR1StaticMaterial() {
        strcpy_s(description.cName, "native_static");
        oStrictSorting.value = FALSE;
    }
    LPCSTR getComment() { return "Native R1 static vertex-colour/texture material"; }
    BOOL canBeLMAPped() { return FALSE; }
    void Compile(CBlender_Compile& compile) {
        IBlender::Compile(compile);
        compile.r_Pass("native_static", "native_static", false, TRUE, TRUE);
        compile.r_Sampler("s_base", compile.L_textures[0], false,
            D3DTADDRESS_WRAP, D3DTEXF_POINT, D3DTEXF_NONE, D3DTEXF_POINT);
        compile.r_End();
    }
};

IBlender* xr_r1_create_static_material() { return xr_new<xrR1StaticMaterial>(); }
#endif
