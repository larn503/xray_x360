#pragma once

#ifdef _XBOX
// Static roofs are handled separately. Keep the dynamic query when the
// segment may cross the camera's nearby horizontal area.
inline bool xr_rain_dynamic_relevant(const Fvector& eye,const Fvector& origin,
    const Fvector& direction,float range,float radius)
{
    if (radius<=0.f) return true;
    const float x=origin.x-eye.x;
    const float end_x=x+direction.x*range;
    if (_min(x,end_x)>radius || _max(x,end_x)<-radius) return false;
    const float z=origin.z-eye.z;
    const float end_z=z+direction.z*range;
    return _min(z,end_z)<=radius && _max(z,end_z)>=-radius;
}
#endif
