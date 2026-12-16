#pragma once

#ifdef _XBOX
#include <d3dx9.h>

HRESULT xr_r1_load_dds_xbox(IDirect3DDevice9* device, const void* data,
    u32 size, IDirect3DTexture9** texture, D3DXIMAGE_INFO* image);
HRESULT xr_r1_load_dds_cube_xbox(IDirect3DDevice9* device, const void* data,
    u32 size, IDirect3DCubeTexture9** texture, D3DXIMAGE_INFO* image);
IDirect3DBaseTexture9* xr_r1_load_named_dds_xbox(
    IDirect3DDevice9* device, LPCSTR name, u32& source_bytes);
IDirect3DBaseTexture9* xr_r1_texture_load_renderer_xbox(
    LPCSTR name, u32& source_bytes);
#endif
