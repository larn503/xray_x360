// Native runtime helpers, included only by the genuine D3DUtils owner.
#ifdef _EDITOR
#error Standalone fixed-function editor drawing is not an Xbox runtime profile
#endif

namespace {
bool du_l_geometry_xbox(resptrcode_geom& geometry, IDirect3DVertexBuffer9* vb,
    IDirect3DIndexBuffer9* ib)
{
    typedef char stride_check[(sizeof(FVF::L) == 16) ? 1 : -1];
    typedef char position_check[(offsetof(FVF::L, p) == 0) ? 1 : -1];
    typedef char color_check[(offsetof(FVF::L, color) == 12) ? 1 : -1];
    const D3DVERTEXELEMENT9 elements[] = {
        {0, offsetof(FVF::L, p), D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, offsetof(FVF::L, color), D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        D3DDECL_END()
    };
    return geometry.create_xbox(elements, 3, sizeof(FVF::L),
        xr_r1_ff_vertex::object_position, vb, ib);
}

void du_material_xbox(const ref_shader& shader, const char* name)
{
    R_ASSERT2(shader && shader->E[0] && !shader->E[0]->passes.empty(), name);
    for (u32 i = 0; i < shader->E[0]->passes.size(); ++i) {
        const SPass& pass = *shader->E[0]->passes[i];
        R_ASSERT2(pass.vs && pass.vs->vs && pass.ps && pass.ps->ps && pass.constants, name);
        ref_constant factor = pass.constants->get("tfactor");
        R_ASSERT2(factor && factor->type == RC_float &&
            (factor->destination & RC_dest_vertex) && factor->vs.cls == RC_1x4 &&
            factor->vs.index < 256, "Native draw utilities require the actual editor tfactor vertex uniform");
    }
    Msg("XBOX_DRAW_MATERIAL name=%s programmable_passes=%u", name, shader->E[0]->passes.size());
}
}
