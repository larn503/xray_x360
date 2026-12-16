#pragma once

// Write the three vertex-shader rows of each bone into the usual R1 constant
// cache. Draw still flushes that cache at the usual point in the pipeline.
inline bool xr_r1_write_skin_palette_xbox(CKinematics& parent,R_constant* constant,u32 count)
{
    if (!constant || constant->destination!=RC_dest_vertex || constant->type!=RC_float ||
        constant->vs.cls!=RC_1x4 || !count || count>XrR1SkinPalette::bones ||
        constant->vs.index+3*count>XrR1SkinPalette::device_registers)
        return false;

    const u32 first=constant->vs.index;
    R_constant_array& cache=RCache.get_ConstantCache_Vertex();
    Fvector4* rows=cache.c_f.access(first);
    for (u32 bone=0;bone<count;++bone,rows+=3) {
        const Fmatrix& m=parent.LL_GetTransform_R(u16(bone));
        rows[0].set(m._11,m._21,m._31,m._41);
        rows[1].set(m._12,m._22,m._32,m._42);
        rows[2].set(m._13,m._23,m._33,m._43);
    }
    cache.c_f.dirty(first,first+3*count);
    cache.b_dirty=TRUE;
    return true;
}
