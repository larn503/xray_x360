// Included only by HW.cpp after the native engine PCH boundary.
#ifndef _XBOX
#error Native HW implementation requires the Xbox platform
#endif

#include "HW.h"

ENGINE_API CHW HW;

#ifdef XR_HW_FAILURE_INJECTION
// Fixture-only fault after real allocations; absent from ordinary production builds.
static unsigned hw_failure_point = 0;
extern "C" void xr_hw_test_failure(unsigned point)
{
    R_ASSERT(point >= 1 && point <= 4);
    hw_failure_point = point;
}
static void hw_inject_failure(unsigned point, HRESULT& result)
{
    if (SUCCEEDED(result) && hw_failure_point == point) {
        hw_failure_point = 0;
        Msg("XBOX_HW_TEST_FAILURE point=%u (after real SDK success)", point);
        result = E_FAIL;
    }
}
#endif

void CHW::CreateD3D()
{
    R_ASSERT2(!pD3D && !pDevice && !pBaseRT && !pBaseZB,
        "Xbox HW factory already owns graphics resources");
    R_ASSERT2(!hD3D9, "Xbox HW must not own a Windows D3D module");
    pD3D = Direct3DCreate9(D3D_SDK_VERSION);
    R_ASSERT2(pD3D, "Xbox Direct3DCreate9 failed");
}

void CHW::DestroyD3D()
{
    R_ASSERT2(!pDevice && !pBaseRT && !pBaseZB,
        "Xbox HW factory destroyed before owned device/surfaces");
    if (pD3D) {
        const ULONG refs = pD3D->Release();
        pD3D = NULL;
        Msg("XBOX_HW_FACTORY_RELEASE refs=%u", refs);
        R_ASSERT2(refs == 1, "Unexpected XDK static Direct3D factory lifetime");
    }
}

void CHW::selectResolution(u32& width, u32& height, BOOL windowed)
{
    R_ASSERT2(!windowed, "Xbox HW does not expose a desktop window mode");
    R_ASSERT2(psCurrentVidMode[0] == 1280 && psCurrentVidMode[1] == 720,
        "Xbox HW currently requires explicit vid_mode 1280x720");
    width = psCurrentVidMode[0];
    height = psCurrentVidMode[1];
}

u32 CHW::selectPresentInterval()
{
    return psDeviceFlags.test(rsVSync) ? D3DPRESENT_INTERVAL_ONE :
        D3DPRESENT_INTERVAL_IMMEDIATE;
}

u32 CHW::selectGPU()
{
    R_ASSERT2(!Caps.bForceGPU_REF && !Caps.bForceGPU_SW && !Caps.bForceGPU_NonPure,
        "Xbox HW does not support PC adapter emulation modes");
    return D3DCREATE_HARDWARE_VERTEXPROCESSING;
}

D3DFORMAT CHW::selectDepthStencil(D3DFORMAT target)
{
    R_ASSERT(pD3D);
    if (FAILED(pD3D->CheckDeviceFormat(DevAdapter, DevT, target,
            D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_SURFACE, D3DFMT_D24S8)) ||
        FAILED(pD3D->CheckDepthStencilMatch(DevAdapter, DevT, target,
            target, D3DFMT_D24S8)))
        return D3DFMT_UNKNOWN;
    return D3DFMT_D24S8;
}

BOOL CHW::support(D3DFORMAT format, DWORD type, DWORD usage)
{
    R_ASSERT(pD3D);
    return SUCCEEDED(pD3D->CheckDeviceFormat(DevAdapter, DevT, Caps.fTarget,
        usage, static_cast<D3DRESOURCETYPE>(type), format));
}

void CHW::CreateDevice(HWND window)
{
    R_ASSERT2(!window, "Xbox HW cannot use a Win32 window");
    R_ASSERT2(!pD3D && !pDevice && !pBaseRT && !pBaseZB,
        "Xbox HW device is already initialized");
    const u32 gpu = selectGPU();
    D3DPRESENT_PARAMETERS parameters;
    ZeroMemory(&parameters, sizeof(parameters));
    selectResolution(parameters.BackBufferWidth, parameters.BackBufferHeight, FALSE);
    CreateD3D();
    DevAdapter = D3DADAPTER_DEFAULT;
    DevT = D3DDEVTYPE_HAL;
    parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
    parameters.BackBufferCount = 1;
    parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    parameters.PresentationInterval = selectPresentInterval();
    parameters.EnableAutoDepthStencil = TRUE;
    parameters.AutoDepthStencilFormat = selectDepthStencil(parameters.BackBufferFormat);
    D3DADAPTER_IDENTIFIER9 adapter;
    ZeroMemory(&adapter, sizeof(adapter));
    const char* stage = "adapter_identifier";
    HRESULT result = pD3D->GetAdapterIdentifier(DevAdapter, 0, &adapter);
    if (SUCCEEDED(result)) {
        stage = "target_format";
        result = pD3D->CheckDeviceFormat(DevAdapter, DevT, parameters.BackBufferFormat,
            D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE, parameters.BackBufferFormat);
    }
    if (SUCCEEDED(result) && parameters.AutoDepthStencilFormat == D3DFMT_UNKNOWN) {
        stage = "depth_format";
        result = E_FAIL;
    }

    IDirect3DDevice9* created = NULL;
    IDirect3DSurface9* target = NULL;
    IDirect3DSurface9* depth = NULL;
#ifdef XR_HW_FAILURE_INJECTION
    hw_inject_failure(1, result);
#endif
    if (SUCCEEDED(result)) {
        stage = "create_device";
        result = pD3D->CreateDevice(DevAdapter, DevT, NULL, gpu, &parameters, &created);
    }
    if (SUCCEEDED(result) && !created) result = E_FAIL;
#ifdef XR_HW_FAILURE_INJECTION
    hw_inject_failure(2, result);
#endif
    if (SUCCEEDED(result)) { stage = "base_target"; result = created->GetRenderTarget(0, &target); }
#ifdef XR_HW_FAILURE_INJECTION
    hw_inject_failure(3, result);
#endif
    if (SUCCEEDED(result)) { stage = "base_depth"; result = created->GetDepthStencilSurface(&depth); }
#ifdef XR_HW_FAILURE_INJECTION
    hw_inject_failure(4, result);
#endif
    D3DSURFACE_DESC target_desc, depth_desc;
    ZeroMemory(&target_desc, sizeof(target_desc));
    ZeroMemory(&depth_desc, sizeof(depth_desc));
    if (SUCCEEDED(result) && (!created || !target || !depth)) result = E_FAIL;
    if (SUCCEEDED(result)) { stage = "target_description"; result = target->GetDesc(&target_desc); }
    if (SUCCEEDED(result)) { stage = "depth_description"; result = depth->GetDesc(&depth_desc); }
    if (SUCCEEDED(result) && (target_desc.Width != parameters.BackBufferWidth ||
        target_desc.Height != parameters.BackBufferHeight ||
        target_desc.Format != parameters.BackBufferFormat ||
        depth_desc.Width != parameters.BackBufferWidth ||
        depth_desc.Height != parameters.BackBufferHeight ||
        depth_desc.Format != parameters.AutoDepthStencilFormat)) result = E_FAIL;
    if (FAILED(result)) {
        Msg("XBOX_HW_PARTIAL_OWNERS temporary=%u%u%u", created != NULL, target != NULL, depth != NULL);
        if (created) created->BlockUntilIdle();
        const ULONG depth_refs = depth ? depth->Release() : 0;
        const ULONG target_refs = target ? target->Release() : 0;
        const ULONG device_refs = created ? created->Release() : 0;
        Msg("XBOX_HW_PARTIAL_RELEASE depth=%u target=%u device=%u", depth_refs, target_refs, device_refs);
        DestroyD3D();
        Msg("XBOX_HW_CREATE_FAILED stage=%s hr=%08x owners=%u%u%u%u", stage, result,
            pD3D != NULL, pDevice != NULL, pBaseRT != NULL, pBaseZB != NULL);
        R_ASSERT2(device_refs == 0, "Xbox HW failed initialization leaked device references");
        FATAL("Xbox HW device/format/base-surface initialization failed");
        return;
    }
    pDevice = created;
    pBaseRT = target;
    pBaseZB = depth;
    DevPP = parameters;
    Caps.fTarget = target_desc.Format;
    Caps.fDepth = depth_desc.Format;
    Caps.id_vendor = adapter.VendorId;
    Caps.id_device = adapter.DeviceId;
    Msg("XBOX_HW_CREATED width=%u height=%u target=%08x depth=%08x interval=%u",
        target_desc.Width, target_desc.Height, target_desc.Format, depth_desc.Format,
        parameters.PresentationInterval);
}

void CHW::DestroyDevice()
{
    if (pDevice) pDevice->BlockUntilIdle();
    ULONG depth_refs = 0, target_refs = 0, device_refs = 0;
    if (pBaseZB) { depth_refs = pBaseZB->Release(); pBaseZB = NULL; }
    if (pBaseRT) { target_refs = pBaseRT->Release(); pBaseRT = NULL; }
    if (pDevice) { device_refs = pDevice->Release(); pDevice = NULL; }
    Msg("XBOX_HW_RELEASE depth=%u target=%u device=%u", depth_refs, target_refs, device_refs);
    DestroyD3D();
    ZeroMemory(&DevPP, sizeof(DevPP));
    Caps.fTarget = D3DFMT_UNKNOWN;
    Caps.fDepth = D3DFMT_UNKNOWN;
    R_ASSERT2(device_refs == 0, "Xbox HW device still has external owners at teardown");
}
