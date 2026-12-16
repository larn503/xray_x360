#pragma once
#ifdef _XBOX
bool xr_r1_rt_create_xbox(unsigned w,unsigned h,D3DFORMAT format,IDirect3DSurface9** surface,IDirect3DTexture9** image);
void xr_r1_rt_destroy_xbox(IDirect3DSurface9* surface);
void xr_r1_rt_set_xbox(IDirect3DSurface9* surface,IDirect3DSurface9* depth);
void xr_r1_rt_clear_color_xbox(IDirect3DSurface9* surface,IDirect3DSurface9* depth,D3DCOLOR color);
void xr_r1_rt_shutdown_xbox();
#endif
