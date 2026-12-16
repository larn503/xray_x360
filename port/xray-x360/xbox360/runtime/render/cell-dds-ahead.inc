// Included by the XCEL loader after the validated cell and visual tables.
namespace {
    bool dds_ahead_active;
    std::vector<u32> dds_cell_starts, dds_cell_visuals;
    std::vector<const IRender_Visual*> dds_visuals;
    std::vector<ref_texture> dds_candidates;
    u32 dds_next, dds_frame = u32(-1);

    void index_cell_textures()
    {
        if (!xr_dds_ahead_start()) return;
        dds_ahead_active = true;
        dds_cell_starts.assign(cells.size()+1,0);
        dds_cell_visuals.resize(fragments.size());
        dds_visuals.assign(meshes.size(),static_cast<const IRender_Visual*>(NULL));
        for (u32 i=0; i<fragments.size(); ++i)
            ++dds_cell_starts[fragments[i].cell+1];
        for (u32 i=1; i<dds_cell_starts.size(); ++i)
            dds_cell_starts[i] += dds_cell_starts[i-1];
        std::vector<u32> cursor(dds_cell_starts);
        for (u32 i=0; i<fragments.size(); ++i) {
            const FragmentRecord& fragment = fragments[i];
            dds_cell_visuals[cursor[fragment.cell]++] = fragment.visual;
        }
    }

    void update_texture_candidates(const Fvector& p)
    {
        if (!dds_ahead_active) return;
        dds_next = 0;
        dds_candidates.clear();
        std::vector<std::pair<float,u32> > ordered;
        ordered.reserve(load_cells.size());
        for (u32 i=0; i<load_cells.size(); ++i) {
            const u32 cell = load_cells[i];
            ordered.push_back(std::make_pair(distance_squared(cells[cell],p.x,p.z),cell));
        }
        std::sort(ordered.begin(),ordered.end());

        std::set<const Shader*> shaders;
        std::set<const CTexture*> seen;
        for (u32 i=0; i<ordered.size(); ++i) {
            const u32 cell = ordered[i].second;
            for (u32 j=dds_cell_starts[cell]; j<dds_cell_starts[cell+1]; ++j) {
                const IRender_Visual* visual = dds_visuals[dds_cell_visuals[j]];
                const Shader* shader = visual ? visual->shader._get() : NULL;
                if (!shader || !shaders.insert(shader).second) continue;
                for (unsigned lod=0; lod<2; ++lod) {
                    const ShaderElement* element = shader->E[lod]._get();
                    if (!element) continue;
                    for (u32 pass=0; pass<element->passes.size(); ++pass) {
                        const SPass* material_pass = element->passes[pass]._get();
                        const STextureList* list = material_pass ? material_pass->T._get() : NULL;
                        if (!list) continue;
                        for (u32 t=0; t<list->size(); ++t) {
                            const ref_texture& texture = (*list)[t].second;
                            if (texture && !texture->flags.bLoaded && seen.insert(texture._get()).second)
                                dds_candidates.push_back(texture);
                        }
                    }
                }
            }
        }
    }

    void offer_next_textures()
    {
        if (!dds_ahead_active || dds_frame == Device.dwFrame) return;
        dds_frame = Device.dwFrame;
        for (unsigned offers=0; offers<4 && dds_next < dds_candidates.size(); ++offers) {
            if (!xr_dds_ahead_offer(*dds_candidates[dds_next],dds_frame))
                return;
            ++dds_next;
        }
    }

    void close_cell_textures()
    {
        if (!dds_ahead_active) return;
        xr_dds_ahead_stop();
        dds_ahead_active = false;
        dds_next = 0;
        dds_frame = u32(-1);
        std::vector<ref_texture>().swap(dds_candidates);
        std::vector<u32>().swap(dds_cell_starts);
        std::vector<u32>().swap(dds_cell_visuals);
        std::vector<const IRender_Visual*>().swap(dds_visuals);
    }
}
