#pragma once

// Published by the cell cache. A separate binding keeps the original XCEL
// geometry and shader interfaces compatible with existing renderer objects.
namespace xr_cell_dynamic {
struct DrawArea {
    float x, z, radius, fog_end;
    bool centered, outside;
};
__declspec(selectany) DrawArea area = {};

inline bool outside_area(const Fsphere& bounds, const Fvector& eye)
{
    if (!area.centered || !(area.radius > 0.f && bounds.R > 0.f)) return false;
    const float limit = area.radius + bounds.R;
    const float dx = bounds.P.x - area.x, dz = bounds.P.z - area.z;
    if (!(dx*dx + dz*dz > limit*limit)) return false;
    const float ex = bounds.P.x - eye.x, ez = bounds.P.z - eye.z;
    const float eye_limit = _max(area.radius, area.fog_end) + bounds.R;
    return ex*ex + ez*ez > eye_limit*eye_limit;
}

class ObjectScope {
    bool previous;
public:
    explicit ObjectScope(ISpatial* object) : previous(area.outside)
    {
        area.outside = outside_area(object->spatial.sphere,Device.vCameraPosition) &&
                       object->dcast_CObject() != NULL;
    }
    ~ObjectScope() { area.outside = previous; }
};
}
