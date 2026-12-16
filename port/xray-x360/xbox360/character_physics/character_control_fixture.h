// Included by the real doorway/first-eye owner after journal declaration.
#include "../../xr_3da/xrGame/ActorControlAccel.h"
static actor_control_factors control_factors(CInifile& settings)
{
    actor_control_factors factors;
    factors.walk=settings.r_float("actor","walk_accel");
    factors.run_back=settings.r_float("actor","run_back_coef");
    factors.run=settings.r_float("actor","run_coef");
    factors.walk_back=settings.r_float("actor","walk_back_coef");
    factors.crouch=settings.r_float("actor","crouch_coef");
    factors.climb=settings.r_float("actor","climb_coef");
    factors.sprint=settings.r_float("actor","sprint_koef");
    factors.run_strafe=settings.line_exist("actor","run_strafe_coef")?settings.r_float("actor","run_strafe_coef"):1.f;
    factors.walk_strafe=settings.line_exist("actor","walk_strafe_coef")?settings.r_float("actor","walk_strafe_coef"):1.f;
    return factors;
}
static Fvector control_command(u32 keys,u32 flags,float model_yaw,const actor_control_factors& factors)
{
    Fvector command;command.set(0,0,0);
    actor_control_local(command,!!(keys&1),!!(keys&2),!!(keys&4),!!(keys&8));
    // Original CheckControls clears opposite-key flags before coefficient selection.
    const bool back=!!(keys&2)&&_abs(command.z)>=EPS;
    const bool strafe=!!(keys&12)&&_abs(command.x)>=EPS;
    actor_control_scale(command,factors,!!(flags&1),back,!!(flags&2),!!(flags&4),!!(flags&8),strafe);
    actor_control_world(command,model_yaw);return command;
}
static void control_math_table(u32 cycle,const actor_control_factors& factors)
{
    const float yaws[]={0,.7f,-1.3f};const u32 flags[]={0,1,2,4,8};
    for(u32 key=0;key<16;++key)for(u32 f=0;f<5;++f)for(u32 y=0;y<3;++y) {
        const Fvector result=control_command(key,flags[f],yaws[y],factors);
        record("CONTROL_MATH cycle=%u keys=%u flags=%u model_yaw=%.9g result=%.9g,%.9g,%.9g\n",
            cycle,key,flags[f],yaws[y],result.x,result.y,result.z);
    }
}
