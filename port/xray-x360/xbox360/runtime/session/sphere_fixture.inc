extern "C" bool xr_sphere_random_accel_enabled;

static void initialize_test_particles(ParticleEffect& effect,u32 count,u32 seed)
{
    effect.p_count=count;
    ZeroMemory(effect.particles,effect.max_particles*sizeof(Particle));
    for (u32 i=0;i<count;++i) {
        Particle& value=effect.particles[i];
        const float tag=float(i)+float(seed&31);
        value.vel.set(0.125f*tag,-0.0625f*tag,2.0f+tag);
        value.pos.set(-tag,tag,2.0f*tag);
        value.color=0x10203040u+seed;
        value.age=tag*0.03125f;
        value.frame=static_cast<u16>(i);
    }
}

static u64 measure_random_accel(PARandomAccel& action,ParticleEffect& effect,bool fast)
{
    initialize_test_particles(effect,32,7);
    Random.seed(0x12345678);
    xr_sphere_random_accel_enabled=fast;
    LARGE_INTEGER begin,end;
    QueryPerformanceCounter(&begin);
    for (unsigned i=0;i<2048;++i) action.Execute(&effect,0.033f);
    QueryPerformanceCounter(&end);
    return end.QuadPart-begin.QuadPart;
}

extern "C" bool xr_verify_sphere_random_accel(u64* proof)
{
    static_assert(sizeof(CRandom)==sizeof(s32),"random state storage changed");
    const bool chosen=xr_sphere_random_accel_enabled;
    const CRandom savedRandom=Random;
    ParticleEffect stock(64),trial(64);
    PARandomAccel action;
    const float steps[]={0.0f,0.033f,-0.0625f,0.25f,2.0f};
    const u32 sizes[]={0,1,2,3,7,17,32,63};
    u32 cases=0,particlesChecked=0,different=0,rngDifferent=0,firstDifferent=0;
    for (u32 seed=0;seed<4096;++seed) {
        const u32 count=sizes[(seed/4)%_countof(sizes)];
        action.gen_acc.type=seed%4==0 ? PDLine : PDSphere;
        action.gen_acc.p1.set(float(seed&31)*0.125f,-0.875f,0.5f);
        action.gen_acc.p2.set(1.25f,-2.5f,0.125f);
        action.gen_acc.radius2=0.03125f*float(seed&7);
        action.gen_acc.radius1=seed%4==1 ? action.gen_acc.radius2 :
            action.gen_acc.radius2+0.125f*(1.0f+float(seed>>5));
        const float dt=steps[(seed/3)%_countof(steps)];
        const s32 rngSeed=static_cast<s32>(0x3c6ef35fu+seed*1664525u);
        initialize_test_particles(stock,count,seed);
        initialize_test_particles(trial,count,seed);
        Random.seed(rngSeed);
        xr_sphere_random_accel_enabled=false;
        action.Execute(&stock,dt);
        const CRandom stockRandom=Random;
        Random.seed(rngSeed);
        xr_sphere_random_accel_enabled=true;
        action.Execute(&trial,dt);
        const CRandom trialRandom=Random;
        if (memcmp(stock.particles,trial.particles,64*sizeof(Particle)) || stock.p_count!=trial.p_count) {
            if (!different) firstDifferent=seed;
            ++different;
        }
        if (memcmp(&stockRandom,&trialRandom,sizeof(CRandom))) ++rngDifferent;
        ++cases;
        particlesChecked+=count;
    }
    action.gen_acc.type=PDSphere;
    action.gen_acc.radius1=1.25f;
    action.gen_acc.radius2=0.125f;
    action.gen_acc.p1.set(0.25f,-0.75f,0.125f);
    for (unsigned pair=0;pair<6;++pair) {
        if (pair&1) {
            proof[6+2*pair+1]=measure_random_accel(action,trial,true);
            proof[6+2*pair]=measure_random_accel(action,stock,false);
        } else {
            proof[6+2*pair]=measure_random_accel(action,stock,false);
            proof[6+2*pair+1]=measure_random_accel(action,trial,true);
        }
        if (memcmp(stock.particles,trial.particles,64*sizeof(Particle))) ++different;
    }
    Random=savedRandom;
    xr_sphere_random_accel_enabled=chosen;
    proof[0]=cases;proof[1]=particlesChecked;proof[2]=different;proof[3]=rngDifferent;
    proof[4]=firstDifferent;proof[5]=6u*2048u*32u;
    return !different && !rngDifferent;
}
