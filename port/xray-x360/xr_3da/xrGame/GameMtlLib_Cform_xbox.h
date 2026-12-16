#pragma once

// Shared by the Xbox level callback and the opt-in CFORM fixture. The caller
// owns the triangles and must load GMLib before calling this function.
#if defined(_XBOX) || defined(XR_PHYSICS_HOST_REFERENCE)
namespace xr_xbox_cform_material {
    struct translation_pair {
        u32 id;
        u16 index;
        translation_pair(u32 material_id, u16 material_index)
            : id(material_id), index(material_index) {}
        bool operator<(const translation_pair& other) const { return id < other.id; }
    };

    inline bool remap(CDB::TRI* tris, u32 count, u32& missing_id)
    {
        xr_vector<translation_pair> translator;
        translator.reserve(GMLib.CountMaterial() + 1);
        translator.push_back(translation_pair(u32(-1),
            u16(GMLib.GetMaterialIdx("default"))));
        u16 index = 0;
        u32 static_count = 1;
        u32 max_static_id = 0;
        for (GameMtlIt it = GMLib.FirstMaterial();
             it != GMLib.LastMaterial(); ++it, ++index) {
            if ((*it)->Flags.test(SGameMtl::flDynamic)) continue;
            ++static_count;
            const u32 id = (*it)->GetID();
            translator.push_back(translation_pair(id, index));
            if (id > max_static_id) max_static_id = id;
        }
        VERIFY(max_static_id < 0xffffu);
        if (static_count >= 128)
            std::sort(translator.begin(), translator.end());

        for (u32 tri_index = 0; tri_index != count; ++tri_index) {
            CDB::TRI& tri = tris[tri_index];
            const u16 old_id = u16(tri.material);
            xr_vector<translation_pair>::const_iterator found = translator.end();
            if (static_count < 128) {
                for (xr_vector<translation_pair>::const_iterator it =
                     translator.begin(); it != translator.end(); ++it) {
                    if (it->id == old_id) { found = it; break; }
                }
            } else {
                xr_vector<translation_pair>::const_iterator it =
                    std::lower_bound(translator.begin(), translator.end(),
                        translation_pair(old_id, 0));
                if (it != translator.end() && it->id == old_id) found = it;
            }
            if (found == translator.end()) {
                missing_id = old_id;
                return false;
            }
            tri.material = found->index;
            SGameMtl* material = GMLib.GetMaterialByIdx(found->index);
            tri.suppress_shadows = material->Flags.is(SGameMtl::flSuppressShadows);
            tri.suppress_wm = material->Flags.is(SGameMtl::flSuppressWallmarks);
        }
        return true;
    }
}
#endif
