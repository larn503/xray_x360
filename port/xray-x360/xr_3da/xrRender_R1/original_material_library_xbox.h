#ifndef XR_ORIGINAL_MATERIAL_LIBRARY_XBOX_H
#define XR_ORIGINAL_MATERIAL_LIBRARY_XBOX_H
#include "level_shader_table_xbox.h"

struct xrOriginalMaterialStats {
    unsigned library_entries, required_entries, loaded_entries;
    unsigned families[4], semantic_hash;
    const char* failure;
    xrOriginalMaterialStats();
};

// Loads only definitions requested by the original level shader table. Every
// requested name must resolve; unrelated library families are not scene data.
// The manager is unchanged on validation failure. No GPU compilation here.
bool xr_r1_load_original_materials(CResourceManager& manager, IReader& library,
    const xr_vector<xr_r1_shader_name>& names, xrOriginalMaterialStats& stats);
void xr_r1_release_original_materials(CResourceManager& manager);
// Add/verify the original AI debug definition alongside existing scene entries.
// Never replace an incompatible live definition; preserve the reader cursor.
bool xr_r1_require_navigation_material(CResourceManager& manager,IReader& library,LPCSTR& error);
#endif
