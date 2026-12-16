#pragma once
#ifdef _XBOX
#include <d3dx9.h>
// Read the current color target without rebinding it or touching render state.
// Outputs remain unchanged on failure. Pixels are numeric 0xAARRGGBB words.
HRESULT xr_r1_screenshot_capture_xbox(IDirect3DDevice9*,xr_vector<u32>&,u32&,u32&);
// Read the last presented front buffer; no current-target fallback.
HRESULT xr_r1_screenshot_front_xbox(IDirect3DDevice9*,xr_vector<u32>&,u32&,u32&);
// JPEG at original size, or genuine 128x128 DXT1 DDS for a savegame thumbnail.
// output must point to an empty buffer owner; failure leaves it empty.
HRESULT xr_r1_screenshot_encode_xbox(IDirect3DDevice9*,const xr_vector<u32>&,u32,u32,bool,ID3DXBuffer**);
#endif
