#ifndef XR_RUNTIME_GRAPHICS_XBOX_H
#define XR_RUNTIME_GRAPHICS_XBOX_H

#ifdef _XBOX
#include <d3d9.h>

// The minimal native title device owner. This does not implement the gameplay
// renderer interface; R1 scene integration remains a separate milestone.
class xrRuntimeGraphics {
    IDirect3D9* direct3d;
    IDirect3DDevice9* device;
    IDirect3DTexture9* readback;
    unsigned width, height;
    bool depth_enabled;
    HRESULT last_error;
    xrRuntimeGraphics(const xrRuntimeGraphics&);
    xrRuntimeGraphics& operator=(const xrRuntimeGraphics&);
public:
    xrRuntimeGraphics();
    ~xrRuntimeGraphics();
    bool initialize(unsigned w, unsigned h);
    bool initialize(unsigned w, unsigned h, bool depth);
    bool clear(DWORD color);
    bool capture(DWORD* pixels, unsigned capacity);
    bool present(DWORD* captured_pixel = NULL);
    bool frame(DWORD color, DWORD* captured_pixel);
    bool shutdown();
    HRESULT error() const { return last_error; }
    IDirect3DDevice9* device_handle() const { return device; } // borrowed
};
#endif
#endif
