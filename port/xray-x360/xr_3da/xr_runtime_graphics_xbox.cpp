#include "../xrCore/xrCore.h"
#include "xr_runtime_graphics_xbox.h"
#include <xgraphics.h>

#ifdef _XBOX
xrRuntimeGraphics::xrRuntimeGraphics()
    : direct3d(NULL), device(NULL), readback(NULL), width(0), height(0),
      depth_enabled(false), last_error(S_OK) {}

xrRuntimeGraphics::~xrRuntimeGraphics() { shutdown(); }

bool xrRuntimeGraphics::initialize(unsigned w, unsigned h)
{
    return initialize(w, h, false);
}

bool xrRuntimeGraphics::initialize(unsigned w, unsigned h, bool depth)
{
    if (direct3d || device || readback || !w || !h || w > 1280 || h > 720) {
        last_error = E_INVALIDARG;
        return false;
    }
    width = w; height = h;
    depth_enabled = depth;
    direct3d = Direct3DCreate9(D3D_SDK_VERSION);
    if (!direct3d) { last_error = E_FAIL; return false; }
    D3DPRESENT_PARAMETERS parameters;
    ZeroMemory(&parameters, sizeof(parameters));
    parameters.BackBufferWidth = width;
    parameters.BackBufferHeight = height;
    parameters.BackBufferFormat = D3DFMT_X8R8G8B8;
    parameters.BackBufferCount = 1;
    parameters.SwapEffect = D3DSWAPEFFECT_DISCARD;
    parameters.PresentationInterval = D3DPRESENT_INTERVAL_ONE;
    parameters.EnableAutoDepthStencil = depth ? TRUE : FALSE;
    parameters.AutoDepthStencilFormat = depth ? D3DFMT_D24S8 : D3DFMT_UNKNOWN;
    last_error = direct3d->CreateDevice(0, D3DDEVTYPE_HAL, NULL,
        D3DCREATE_HARDWARE_VERTEXPROCESSING, &parameters, &device);
    if (FAILED(last_error)) return false;
    last_error = device->CreateTexture(width, height, 1, 0,
        D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &readback, NULL);
    return SUCCEEDED(last_error);
}

bool xrRuntimeGraphics::frame(DWORD color, DWORD* pixel)
{
    return clear(color) && present(pixel);
}

bool xrRuntimeGraphics::clear(DWORD color)
{
    if (!device || !readback) { last_error = E_UNEXPECTED; return false; }
    last_error = device->Clear(0, NULL, D3DCLEAR_TARGET |
        (depth_enabled ? D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL : 0), color, 1.0f, 0);
    return SUCCEEDED(last_error);
}

bool xrRuntimeGraphics::capture(DWORD* pixels, unsigned capacity)
{
    if (!device || !readback || !pixels || capacity < width * height) {
        last_error = E_INVALIDARG; return false;
    }
    last_error = device->Resolve(D3DRESOLVE_RENDERTARGET0, NULL, readback,
        NULL, 0, 0, NULL, 1.0f, 0, NULL);
    if (FAILED(last_error)) return false;
    device->BlockUntilIdle();
    D3DLOCKED_RECT locked;
    last_error = readback->LockRect(0, &locked, NULL, D3DLOCK_READONLY);
    if (FAILED(last_error)) return false;
    XGUntileSurface(pixels, width * 4, NULL, locked.pBits,
        width, height, NULL, 4);
    last_error = readback->UnlockRect(0);
    return SUCCEEDED(last_error);
}

bool xrRuntimeGraphics::present(DWORD* pixel)
{
    if (!device) { last_error = E_UNEXPECTED; return false; }
    if (pixel) {
        DWORD* linear = static_cast<DWORD*>(xr_malloc(width * height * 4));
        if (!linear) { last_error = E_OUTOFMEMORY; return false; }
        if (!capture(linear, width * height)) { xr_free(linear); return false; }
        *pixel = linear[(height / 2) * width + width / 2];
        xr_free(linear);
    }
    last_error = device->Present(NULL, NULL, NULL, NULL);
    return SUCCEEDED(last_error);
}

bool xrRuntimeGraphics::shutdown()
{
    const bool had_resources = direct3d || device || readback;
    if (device) device->BlockUntilIdle();
    ULONG texture_refs = 0, device_refs = 0, d3d_refs = 0;
    bool direct3d_released = true;
    if (readback) { texture_refs = readback->Release(); readback = NULL; }
    if (device) { device_refs = device->Release(); device = NULL; }
    if (direct3d) {
        // XDK's Direct3D interface has static lifetime: its compatibility
        // Release operation returns 1. Device/resources are real refcounts.
        d3d_refs = direct3d->Release();
        direct3d_released = d3d_refs == 1;
        direct3d = NULL;
    }
    if (had_resources) Msg("GRAPHICS_RELEASE texture=%u device=%u d3d=%u",
        texture_refs, device_refs, d3d_refs);
    return !texture_refs && !device_refs && direct3d_released;
}
#endif
