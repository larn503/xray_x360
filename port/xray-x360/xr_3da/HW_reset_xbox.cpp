#include "stdafx.h"
#include "HW.h"

#ifndef _XBOX
#error Native CHW reset requires the Xbox SDK
#endif

#ifdef XR_HW_RESET_FAILURE_INJECTION
static unsigned reset_failure_point = 0;
extern "C" void xr_hw_reset_test_failure(unsigned point)
{
    R_ASSERT(point >= 1 && point <= 4);
    reset_failure_point = point;
}
static void reset_inject_failure(unsigned point, HRESULT& result)
{
    if (SUCCEEDED(result) && reset_failure_point == point) {
        reset_failure_point = 0;
        Msg("XBOX_HW_RESET_TEST_FAILURE point=%u after_real_sdk_success", point);
        result = E_FAIL;
    }
}
#endif

void CHW::Reset(HWND window)
{
    if (window || !pD3D || !pDevice || !pBaseRT || !pBaseZB || hD3D9) {
        Msg("XBOX_HW_RESET_INVALID window=%u owners=%u%u%u%u", window != NULL,
            pD3D != NULL, pDevice != NULL, pBaseRT != NULL, pBaseZB != NULL);
        FATAL("Xbox HW reset requires its actual initialized graphics owner");
        return;
    }
    D3DPRESENT_PARAMETERS parameters = DevPP;
    selectResolution(parameters.BackBufferWidth, parameters.BackBufferHeight, FALSE);
    parameters.PresentationInterval = selectPresentInterval();
    pDevice->BlockUntilIdle();
    const ULONG old_depth_refs = pBaseZB->Release();
    pBaseZB = NULL;
    const ULONG old_target_refs = pBaseRT->Release();
    pBaseRT = NULL;
    Msg("XBOX_HW_RESET_BEGIN depth=%u target=%u width=%u height=%u interval=%u",
        old_depth_refs, old_target_refs, parameters.BackBufferWidth,
        parameters.BackBufferHeight, parameters.PresentationInterval);

    const char* stage = "sdk_reset";
    HRESULT result = pDevice->Reset(&parameters);
    Msg("XBOX_HW_RESET_SDK hr=%08x", result);
    IDirect3DSurface9* target = NULL;
    IDirect3DSurface9* depth = NULL;
#ifdef XR_HW_RESET_FAILURE_INJECTION
    reset_inject_failure(1, result);
#endif
    if (SUCCEEDED(result)) { stage = "base_target"; result = pDevice->GetRenderTarget(0, &target); }
    if (SUCCEEDED(result) && !target) result = E_FAIL;
#ifdef XR_HW_RESET_FAILURE_INJECTION
    reset_inject_failure(2, result);
#endif
    if (SUCCEEDED(result)) { stage = "base_depth"; result = pDevice->GetDepthStencilSurface(&depth); }
    if (SUCCEEDED(result) && !depth) result = E_FAIL;
#ifdef XR_HW_RESET_FAILURE_INJECTION
    reset_inject_failure(3, result);
#endif
    D3DSURFACE_DESC target_desc, depth_desc;
    ZeroMemory(&target_desc, sizeof(target_desc));
    ZeroMemory(&depth_desc, sizeof(depth_desc));
    if (SUCCEEDED(result)) { stage = "target_description"; result = target->GetDesc(&target_desc); }
    if (SUCCEEDED(result)) { stage = "depth_description"; result = depth->GetDesc(&depth_desc); }
    if (SUCCEEDED(result)) {
        stage = "surface_contract";
        if (target_desc.Width != parameters.BackBufferWidth ||
            target_desc.Height != parameters.BackBufferHeight ||
            target_desc.Format != parameters.BackBufferFormat ||
            depth_desc.Width != parameters.BackBufferWidth ||
            depth_desc.Height != parameters.BackBufferHeight ||
            depth_desc.Format != parameters.AutoDepthStencilFormat)
            result = E_FAIL;
    }
#ifdef XR_HW_RESET_FAILURE_INJECTION
    reset_inject_failure(4, result);
#endif
    if (FAILED(result)) {
        const ULONG depth_refs = depth ? depth->Release() : 0;
        const ULONG target_refs = target ? target->Release() : 0;
        Msg("XBOX_HW_RESET_PARTIAL_RELEASE depth=%u target=%u", depth_refs, target_refs);
        DestroyDevice();
        Msg("XBOX_HW_RESET_FAILED stage=%s hr=%08x owners=%u%u%u%u", stage, result,
            pD3D != NULL, pDevice != NULL, pBaseRT != NULL, pBaseZB != NULL);
        FATAL("Xbox HW SDK reset or base surface reacquisition failed");
        return;
    }
    pBaseRT = target;
    pBaseZB = depth;
    DevPP = parameters;
    Caps.fTarget = target_desc.Format;
    Caps.fDepth = depth_desc.Format;
    Msg("XBOX_HW_RESET_READY width=%u height=%u target=%08x depth=%08x interval=%u",
        target_desc.Width, target_desc.Height, target_desc.Format, depth_desc.Format,
        parameters.PresentationInterval);
}
