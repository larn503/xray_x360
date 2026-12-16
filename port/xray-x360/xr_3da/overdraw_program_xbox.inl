// Private native screen pass used only by Device_overdraw_xbox.cpp.
// Programs are generated/cached/released by the actual ResourceManager.
#include "ResourceManager.h"
#include "tss.h"
#include "xrRender_R1/r1_ff_geometry_xbox.h"

class xr_overdraw_program_xbox {
    ref_state state;
    ref_geom geometry;
    bool touched;
public:
    xr_overdraw_program_xbox():touched(false) {}
    bool bind() {
        if (!HW.pDevice || !Device.Resources || !RCache.Vertex.Buffer()) return false;
        CSimulator simulator;
        simulator.SetColor(0,D3DTA_DIFFUSE,D3DTOP_SELECTARG1,D3DTA_DIFFUSE);
        simulator.SetAlpha(0,D3DTA_DIFFUSE,D3DTOP_SELECTARG1,D3DTA_DIFFUSE);
        simulator.SetColor(1,D3DTA_CURRENT,D3DTOP_DISABLE,D3DTA_CURRENT);
        simulator.SetAlpha(1,D3DTA_CURRENT,D3DTOP_DISABLE,D3DTA_CURRENT);
        state=Device.Resources->_CreateState(simulator.GetContainer());
        if (!state || !xr_r1_create_ff_geometry_xbox(geometry,xr_r1_ff_tl,
            RCache.Vertex.Buffer(),RCache.QuadIB)) return false;
        CTexture* textures[16]={NULL};
        touched=true;
        return Device.Resources->ApplyLegacyPass_xbox(state._get(),geometry._get(),
            textures,Fidentity,NULL,NULL) &&
            SUCCEEDED(HW.pDevice->SetVertexDeclaration(geometry->dcl->dcl));
    }
    ~xr_overdraw_program_xbox() {
        if (!touched || !HW.pDevice) return;
        // Diagnostic mode only. Do not free an active temporary declaration
        // before all of its UP draws finish, or leave it bound during teardown.
        HW.pDevice->BlockUntilIdle();
        CHK_DX(HW.pDevice->SetVertexDeclaration(NULL));
        CHK_DX(HW.pDevice->SetVertexShader(NULL));
        CHK_DX(HW.pDevice->SetPixelShader(NULL));
    }
};
