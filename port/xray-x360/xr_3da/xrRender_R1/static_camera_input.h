#ifndef XR_R1_STATIC_CAMERA_INPUT_H
#define XR_R1_STATIC_CAMERA_INPUT_H
inline float xr_r1_camera_axis(short value, int dead_zone)
{
    if (dead_zone < 0 || dead_zone >= 32767) return 0;
    int magnitude = value < 0 ? -int(value) : int(value);
    if (magnitude <= dead_zone) return 0;
    if (magnitude > 32767) magnitude = 32767;
    const float result = float(magnitude - dead_zone) / float(32767 - dead_zone);
    return value < 0 ? -result : result;
}

struct xr_r1_camera_ground_basis {
    float forward_x, forward_z, right_x, right_z;
};
// Rotate the horizontal movement axes by the same heading used for the view.
// Input base direction is normalized on the ground plane. Pitch must not
// make ordinary forward movement climb or descend.
inline xr_r1_camera_ground_basis xr_r1_camera_ground_axes(float base_x,
    float base_z, float sin_yaw, float cos_yaw)
{
    xr_r1_camera_ground_basis result;
    result.forward_x=base_x*cos_yaw+base_z*sin_yaw;
    result.forward_z=base_z*cos_yaw-base_x*sin_yaw;
    result.right_x=result.forward_z;
    result.right_z=-result.forward_x;
    return result;
}
#endif
