#pragma once

// The diagnostic loader installs this only while it owns a level cell pack.
struct xr_cell_geometry_binding {
    bool (*draw)(const IRender_Visual*, SGeometry*, u32, u32);
    void (*update)(const Fvector&);
    bool diagnostic, radial_fog;
    float fog_end, fog_fade;
};

__declspec(selectany) xr_cell_geometry_binding xr_cell_geometry_xbox = {0, 0, false, false, 0.f, 0.f};
