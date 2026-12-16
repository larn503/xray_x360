#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "r1_texture_dds_xbox.h"

IDirect3DBaseTexture9* xr_r1_texture_load_renderer_xbox(
    LPCSTR name, u32& memory_size)
{
    return xr_r1_load_named_dds_xbox(HW.pDevice, name, memory_size);
}

IDirect3DBaseTexture9* CRender::texture_load(LPCSTR name, u32& memory_size)
{
    return xr_r1_texture_load_renderer_xbox(name, memory_size);
}
#endif
