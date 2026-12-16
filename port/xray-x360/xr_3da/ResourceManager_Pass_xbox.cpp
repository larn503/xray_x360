#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "ResourceManager.h"

R_constant_table* CResourceManager::_CreateConstantTable(R_constant_table& source)
{
    if (source.empty()) return NULL;
    for (u32 index = 0; index < v_constant_tables.size(); ++index)
        if (v_constant_tables[index]->equal(source))
            return v_constant_tables[index];
    R_constant_table* table = xr_new<R_constant_table>(source);
    table->dwFlags |= xr_resource_flagged::RF_REGISTERED;
    v_constant_tables.push_back(table);
    return table;
}

void CResourceManager::_DeleteConstantTable(const R_constant_table* table)
{
    if (!(table->dwFlags & xr_resource_flagged::RF_REGISTERED)) return;
    xr_vector<R_constant_table*>::iterator item = v_constant_tables.begin();
    for (; item != v_constant_tables.end(); ++item) {
        if (*item == table) {
            v_constant_tables.erase(item);
            return;
        }
    }
    Msg("! ERROR: Failed to find compiled constant-table");
}

BOOL SPass::equal(ref_state& state_ref, ref_ps& ps_ref,
    ref_vs& vs_ref, ref_ctable& constants_ref,
    ref_texture_list& textures_ref, ref_matrix_list&,
    ref_constant_list& bindings_ref)
{
    if (state != state_ref) return FALSE;
    if (ps != ps_ref) return FALSE;
    if (vs != vs_ref) return FALSE;
    if (constants != constants_ref) return FALSE;
    if (T != textures_ref) return FALSE;
    if (C != bindings_ref) return FALSE;
    return TRUE;
}

SPass* CResourceManager::_CreatePass(ref_state& state, ref_ps& ps,
    ref_vs& vs, ref_ctable& constants, ref_texture_list& textures,
    ref_matrix_list& matrices, ref_constant_list& bindings)
{
    for (u32 index = 0; index < v_passes.size(); ++index)
        if (v_passes[index]->equal(state, ps, vs, constants,
            textures, matrices, bindings)) return v_passes[index];

    SPass* pass = xr_new<SPass>();
    pass->dwFlags |= xr_resource_flagged::RF_REGISTERED;
    pass->state = state;
    pass->ps = ps;
    pass->vs = vs;
    pass->constants = constants;
    pass->T = textures;
    pass->C = bindings;
    v_passes.push_back(pass);
    return pass;
}

void CResourceManager::_DeletePass(const SPass* pass)
{
    if (!(pass->dwFlags & xr_resource_flagged::RF_REGISTERED)) return;
    xr_vector<SPass*>::iterator item = v_passes.begin();
    for (; item != v_passes.end(); ++item) {
        if (*item == pass) {
            v_passes.erase(item);
            return;
        }
    }
    Msg("! ERROR: Failed to find compiled pass");
}
#endif
