#ifndef ACTOR_CONTROL_ACCEL_H
#define ACTOR_CONTROL_ACCEL_H
// Arithmetic extracted from CActor::g_cl_CheckControls. Gameplay eligibility and
// state transitions stay with the caller; this does not fabricate a game actor.
struct actor_control_factors {
    float walk,run_back,run,walk_back,crouch,climb,sprint,run_strafe,walk_strafe;
};
IC void actor_control_local(Fvector& acceleration,bool forward,bool back,bool left,bool right)
{
    if(forward)acceleration.z+=1;
    if(back)acceleration.z+=-1;
    if(left)acceleration.x+=-1;
    if(right)acceleration.x+=1;
}
IC void actor_control_scale(Fvector& acceleration,const actor_control_factors& factors,
    bool accelerated,bool back,bool crouch,bool climb,bool sprint,bool strafe)
{
    float scale=acceleration.magnitude();
    if(scale>EPS) {
        scale=factors.walk/scale;
        if(accelerated) {
            if(back)scale*=factors.run_back;else scale*=factors.run;
        } else if(back)scale*=factors.walk_back;
        if(crouch)scale*=factors.crouch;
        if(climb)scale*=factors.climb;
        if(sprint)scale*=factors.sprint;
        if(strafe&&!crouch) {
            if(accelerated)scale*=factors.run_strafe;else scale*=factors.walk_strafe;
        }
        acceleration.mul(scale);
    }
}
IC void actor_control_world(Fvector& acceleration,float model_yaw)
{
    Fmatrix orientation;orientation.rotateY(-model_yaw);orientation.transform_dir(acceleration);
}
#endif
