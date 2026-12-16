// Included after RandVec in the existing particle core translation unit.
extern "C" void xr_apply_sphere_random_accel(const pDomain& domain,Particle* particles,u32 count,float dt)
{
    const float inner=domain.radius2;
    const float span=domain.radius1-inner;
    const pVector origin=domain.p1;
    for (u32 i=0;i<count;++i) {
        pVector unit=RandVec()-vHalf;
        unit.normalize_safe();
        const pVector acceleration=origin+unit*(inner+drand48()*span);
        particles[i].vel+=acceleration*dt;
    }
}
