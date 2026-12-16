#ifndef XR_ORIGINAL_CAMERA_FLIGHT_H
#define XR_ORIGINAL_CAMERA_FLIGHT_H

struct xr_original_flight_velocity { float x,y,z; };

inline xr_original_flight_velocity xr_original_camera_flight(float forward_x,float forward_z,
    float right_x,float right_z,float pitch_sine,float pitch_cosine,float lateral,float forward)
{
    xr_original_flight_velocity result;
    result.x=forward_x*pitch_cosine*forward+right_x*lateral;
    result.y=pitch_sine*forward;
    result.z=forward_z*pitch_cosine*forward+right_z*lateral;
    return result;
}

inline bool xr_original_camera_flight_test()
{
    const float q=.7071067811865476f;
    const xr_original_flight_velocity straight=xr_original_camera_flight(0,1,1,0,0,1,0,1);
    const xr_original_flight_velocity turned=xr_original_camera_flight(1,0,0,-1,0,1,0,1);
    const xr_original_flight_velocity rising=xr_original_camera_flight(0,1,1,0,q,q,0,1);
    const xr_original_flight_velocity vertical=xr_original_camera_flight(0,1,1,0,1,0,0,1);
    const xr_original_flight_velocity strafe=xr_original_camera_flight(0,1,1,0,q,q,1,0);
    const xr_original_flight_velocity diagonal=xr_original_camera_flight(0,1,1,0,q,q,1,1);
    return straight.x==0 && straight.y==0 && straight.z==1 &&
        turned.x==1 && turned.y==0 && turned.z==0 &&
        rising.x==0 && rising.y==q && rising.z==q &&
        rising.y*rising.y+rising.z*rising.z>.99999f &&
        rising.y*rising.y+rising.z*rising.z<1.00001f &&
        vertical.x==0 && vertical.y==1 && vertical.z==0 &&
        strafe.x==1 && strafe.y==0 && strafe.z==0 &&
        diagonal.x==1 && diagonal.y==q && diagonal.z==q;
}

#endif
