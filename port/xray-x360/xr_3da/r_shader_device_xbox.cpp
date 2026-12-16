#include "stdafx.h"
#pragma hdrstop

#ifdef _XBOX
#include "r_shader_device_xbox.h"

HRESULT xr_r1_create_vs_xbox(IDirect3DDevice9* device, ID3DXBuffer* code,
    ID3DXConstantTable* metadata, IDirect3DVertexShader9** shader,
    R_constant_table* constants)
{
    if (!device || !code || !metadata || !shader || !constants) return E_INVALIDARG;
    *shader = NULL;
    HRESULT result = device->CreateVertexShader((DWORD*)code->GetBufferPointer(), shader);
    if (FAILED(result)) return result;
    if (constants->parse_xbox(metadata, RC_dest_vertex)) return S_OK;
    (*shader)->Release();
    *shader = NULL;
    return E_FAIL;
}

HRESULT xr_r1_create_ps_xbox(IDirect3DDevice9* device, ID3DXBuffer* code,
    ID3DXConstantTable* metadata, IDirect3DPixelShader9** shader,
    R_constant_table* constants)
{
    if (!device || !code || !metadata || !shader || !constants) return E_INVALIDARG;
    *shader = NULL;
    HRESULT result = device->CreatePixelShader((DWORD*)code->GetBufferPointer(), shader);
    if (FAILED(result)) return result;
    if (constants->parse_xbox(metadata, RC_dest_pixel)) return S_OK;
    (*shader)->Release();
    *shader = NULL;
    return E_FAIL;
}
#endif
