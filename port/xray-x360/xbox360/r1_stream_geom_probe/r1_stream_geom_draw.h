#ifndef XR_R1_STREAM_GEOM_DRAW_H
#define XR_R1_STREAM_GEOM_DRAW_H

#include <xgraphics.h>
#include <math.h>

// Probe-only: choose one valid triangle from the first real VB/IB, without
// saving source positions or indices outside the temporary Xenia process.
static bool xr_probe_triangle(CLocatorAPI& locator, float constants[12],
    u32* stride_out, u32* vertices_out, u32* triangle_out)
{
    CStreamReader* root = locator.rs_open("$probe$", "level.geom");
    if (!root) return false;
    CStreamReader* vb = root->open_chunk(9);
    CStreamReader* ib = root->open_chunk(10);
    u8* payload = 0;
    u8* index_bytes = 0;
    bool found = false;
    do {
        if (!vb || !ib) break;
        u32 vb_count = 0, ib_count = 0, vertex_count = 0, index_count = 0;
        if (!xr_level_geom_read_count_le(*vb, 20, &vb_count) || !vb_count ||
            !xr_level_geom_read_count_le(*ib, 4, &ib_count) || !ib_count) break;
        D3DVERTEXELEMENT9 mapped[MAXD3DDECLLENGTH + 1];
        u32 position_offset = 0xffffffff;
        u32 length = 0;
        for (; length < MAXD3DDECLLENGTH + 1; ++length) {
            xr_level_geom_decl field;
            if (!xr_level_geom_read_decl_le(*vb, &field) ||
                !xr_level_geom_xbox_decl(field, &mapped[length])) break;
            if (field.stream == 0xff) { ++length; break; }
            if (field.type == 2 && field.usage == D3DDECLUSAGE_POSITION &&
                field.usage_index == 0) position_offset = field.offset;
        }
        if (!length || length > MAXD3DDECLLENGTH + 1 ||
            mapped[length - 1].Stream != 0xff || position_offset == 0xffffffff) break;
        const u32 stride = D3DXGetDeclVertexSize(mapped, 0);
        if (!stride || stride > 128 || position_offset > stride - 12 ||
            !xr_level_geom_read_u32_le(*vb, &vertex_count) ||
            !vertex_count || vertex_count > vb->elapsed() / stride ||
            !xr_level_geom_read_count_le(*ib, 2, &index_count)) break;
        const u32 triangle_limit = index_count / 3 < 4096 ? index_count / 3 : 4096;
        if (!triangle_limit) break;
        payload = xr_alloc<u8>(vertex_count * stride);
        index_bytes = xr_alloc<u8>(triangle_limit * 6);
        if (!payload || !index_bytes) break;
        vb->r(payload, vertex_count * stride);
        ib->r(index_bytes, triangle_limit * 6);
        for (u32 triangle = 0; triangle < triangle_limit && !found; ++triangle) {
            u16 index[3];
            float p[3][3];
            bool valid = true;
            for (u32 v = 0; v < 3; ++v) {
                index[v] = xr_read_le16(index_bytes + triangle * 6 + v * 2);
                if (index[v] >= vertex_count) { valid = false; break; }
                const u8* source = payload + index[v] * stride + position_offset;
                for (u32 axis = 0; axis < 3; ++axis) {
                    union { u32 bits; float value; } number;
                    number.bits = xr_read_le32(source + axis * 4);
                    p[v][axis] = number.value;
                    if (!(p[v][axis] > -100000.0f && p[v][axis] < 100000.0f))
                        valid = false;
                }
            }
            if (!valid) continue;
            double a[3], b[3], aa = 0, ab = 0, bb = 0;
            for (u32 axis = 0; axis < 3; ++axis) {
                a[axis] = double(p[1][axis]) - p[0][axis];
                b[axis] = double(p[2][axis]) - p[0][axis];
                aa += a[axis] * a[axis];
                ab += a[axis] * b[axis];
                bb += b[axis] * b[axis];
            }
            const double determinant = aa * bb - ab * ab;
            if (!(determinant > 1.0 && determinant < 1.0e18)) continue;
            for (u32 axis = 0; axis < 3; ++axis) {
                const double dual_a = (bb * a[axis] - ab * b[axis]) / determinant;
                const double dual_b = (aa * b[axis] - ab * a[axis]) / determinant;
                constants[axis] = float(dual_a + 0.5 * dual_b);
                constants[4 + axis] = float(0.9 * dual_b);
                constants[8 + axis] = p[0][axis];
            }
            constants[3] = -0.5f;
            constants[7] = -0.4f;
            constants[11] = 0.0f;
            *stride_out = stride;
            *vertices_out = vertex_count;
            *triangle_out = triangle;
            found = true;
        }
    } while (false);
    if (index_bytes) xr_free(index_bytes);
    if (payload) xr_free(payload);
    if (vb) vb->close();
    if (ib) ib->close();
    locator.r_close(root);
    return found;
}

static bool xr_probe_compile(const char* source, const char* profile,
    ID3DXBuffer** code)
{
    ID3DXBuffer* errors = 0;
    const HRESULT result = D3DXCompileShader(source, (UINT)strlen(source),
        0, 0, "main", profile, 0, code, &errors, 0);
    if (errors) errors->Release();
    return SUCCEEDED(result) && *code;
}

static bool xr_probe_draw(CLocatorAPI& locator, IDirect3DDevice9* device,
    xr_vector<svector<D3DVERTEXELEMENT9, MAXD3DDECLLENGTH + 1> >& declarations,
    xr_vector<IDirect3DVertexBuffer9*>& vertices,
    xr_vector<IDirect3DIndexBuffer9*>& indices, u32* triangle_out,
    u32* pixels_out)
{
    if (declarations.empty() || vertices.empty() || indices.empty()) return false;
    float constants[12];
    u32 stride = 0, vertex_count = 0, triangle = 0;
    if (!xr_probe_triangle(locator, constants, &stride, &vertex_count, &triangle))
        return false;
    const char* vertex_source =
        "float4 axisX:register(c0);float4 axisY:register(c1);"
        "float4 origin:register(c2);"
        "float4 main(float4 position:POSITION):POSITION {"
        "float3 d=position.xyz-origin.xyz;"
        "return float4(dot(axisX.xyz,d)+axisX.w,"
        "dot(axisY.xyz,d)+axisY.w,0.5,1.0);}";
    const char* pixel_source =
        "float4 main():COLOR {return float4(0.1,0.9,0.2,1.0);}";
    ID3DXBuffer* code = 0;
    IDirect3DVertexShader9* vs = 0;
    IDirect3DPixelShader9* ps = 0;
    IDirect3DVertexDeclaration9* declaration = 0;
    IDirect3DTexture9* readback = 0;
    u8* linear = 0;
    bool valid = false;
    do {
        if (!xr_probe_compile(vertex_source, "vs_2_0", &code)) break;
        const HRESULT vs_result = device->CreateVertexShader(
            (DWORD*)code->GetBufferPointer(), &vs);
        code->Release(); code = 0;
        if (FAILED(vs_result)) break;
        if (!xr_probe_compile(pixel_source, "ps_2_0", &code)) break;
        const HRESULT ps_result = device->CreatePixelShader(
            (DWORD*)code->GetBufferPointer(), &ps);
        code->Release(); code = 0;
        if (FAILED(ps_result)) break;
        if (FAILED(device->CreateVertexDeclaration(declarations[0].begin(),
            &declaration))) break;
        XVIDEO_MODE mode;
        XGetVideoMode(&mode);
        const u32 width = mode.dwDisplayWidth < 1280 ? mode.dwDisplayWidth : 1280;
        const u32 height = mode.dwDisplayHeight < 720 ? mode.dwDisplayHeight : 720;
        if (!width || !height || FAILED(device->CreateTexture(width, height, 1,
            0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &readback, 0))) break;
        if (FAILED(device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE)) ||
            FAILED(device->SetRenderState(D3DRS_ZENABLE, FALSE)) ||
            FAILED(device->Clear(0, 0, D3DCLEAR_TARGET,
                D3DCOLOR_XRGB(12, 16, 29), 1.0f, 0)) ||
            FAILED(device->SetVertexDeclaration(declaration)) ||
            FAILED(device->SetVertexShader(vs)) ||
            FAILED(device->SetPixelShader(ps)) ||
            FAILED(device->SetVertexShaderConstantF(0, constants, 3)) ||
            FAILED(device->SetStreamSource(0, vertices[0], 0, stride)) ||
            FAILED(device->SetIndices(indices[0])) ||
            FAILED(device->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0,
                vertex_count, triangle * 3, 1))) break;
        device->Resolve(D3DRESOLVE_RENDERTARGET0, 0, readback,
            0, 0, 0, 0, 1.0f, 0, 0);
        device->BlockUntilIdle();
        D3DLOCKED_RECT locked;
        if (FAILED(readback->LockRect(0, &locked, 0, D3DLOCK_READONLY)) ||
            !locked.pBits) break;
        const u32 row_bytes = width * 4;
        linear = xr_alloc<u8>(row_bytes * height);
        if (linear) XGUntileSurface(linear, row_bytes, 0, locked.pBits,
            width, height, 0, 4);
        readback->UnlockRect(0);
        if (!linear) break;
        const u32* pixels = (const u32*)linear;
        u32 colored = 0;
        for (u32 i = 0; i < width * height; ++i)
            if ((pixels[i] & 0x00ffffff) != 0x000c101d) ++colored;
        const u32 center = pixels[(height * 55 / 100) * width + width / 2];
        if (colored < 1000 || colored >= width * height / 2 ||
            (center & 0x00ffffff) == 0x000c101d) break;
        *triangle_out = triangle;
        *pixels_out = colored;
        valid = true;
    } while (false);
    if (linear) xr_free(linear);
    if (readback) readback->Release();
    if (declaration) declaration->Release();
    if (ps) ps->Release();
    if (vs) vs->Release();
    if (code) code->Release();
    return valid;
}

#endif
