#ifndef ACTOR_CAMERA_POSITION_H
#define ACTOR_CAMERA_POSITION_H
// Shared original CActor::CameraHeight and cam_Update stair-position math.
IC float actor_camera_height(float factor,const Fbox& box)
{
    Fvector size;box.getsize(size);return factor*size.y;
}
IC void actor_camera_stair_position(Fvector& point,float dt,float current_y,bool on_ground,float& previous_y)
{
    if(on_ground&&(current_y-previous_y>0)) {
        previous_y+=dt*1.5f;
        if(previous_y>current_y)previous_y=current_y;
        if(current_y-previous_y>0.2f)previous_y=current_y-0.2f;
        point.y+=previous_y-current_y;
    } else previous_y=current_y;
}
#endif
