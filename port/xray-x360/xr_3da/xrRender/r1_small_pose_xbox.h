#pragma once

// Bound the apparent diameter of an animated visual in both screen axes.
// A non-uniform transform can enlarge its local sphere. The largest row
// sum of A*A^T bounds the squared scale even for a sheared transform.
inline bool xr_r1_small_pose_xbox(const Fsphere& sphere, const Fmatrix& world)
{
    Fvector offset;
    world.transform_tiny(offset, sphere.P);
    offset.sub(Device.vCameraPosition);
    const float depth = Device.vCameraDirection.dotproduct(offset);
    if (!(depth > 0.f && sphere.R > 0.f)) return false;

    const float ij = _abs(world.i.dotproduct(world.j));
    const float ik = _abs(world.i.dotproduct(world.k));
    const float jk = _abs(world.j.dotproduct(world.k));
    const float scale2 = _max(world.i.square_magnitude()+ij+ik,
                             _max(world.j.square_magnitude()+ij+jk,
                                  world.k.square_magnitude()+ik+jk));
    const float radius = sphere.R * _sqrt(scale2);
    if (!(depth > radius)) return false;
    const float pixels = _max(_abs(Device.mProject._11)*Device.dwWidth,
                              _abs(Device.mProject._22)*Device.dwHeight);
    const float numerator = radius * pixels;
    const float limit = 36.f * (depth-radius);
    // Off-axis projection amplifies a displacement along view depth.
    return numerator*numerator*offset.square_magnitude() < limit*limit*depth*depth;
}
