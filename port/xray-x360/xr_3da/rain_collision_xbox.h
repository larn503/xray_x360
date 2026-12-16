#pragma once

#ifdef _XBOX
class CObjectSpace;
class CObject;

namespace xr_rain_collision_xbox
{
    void reset();
    BOOL pick(CObjectSpace& space, const Fvector& origin, const Fvector& direction,
              float& range, CObject* ignore);
}
#endif
