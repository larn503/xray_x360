extern "C" void xr_particle_color_size(ParticleEffect* effect,const PATargetColor& color,
    const PATargetSize& size,float dt)
{
    const float colorScale=color.scale*dt;
    const float sizeScaleX=size.scale.x*dt;
    const float sizeScaleY=size.scale.y*dt;
    const float sizeScaleZ=size.scale.z*dt;
    const bool packFast=xr_fast_particle_color_enabled && color_action_unit_range(color,colorScale);
    for(u32 i=0;i<effect->p_count;++i){
        Particle& value=effect->particles[i];
        Fcolor input,output;
        input.set(value.color);
        output.set(input.r+(color.color.x-input.r)*colorScale,input.g+(color.color.y-input.g)*colorScale,
            input.b+(color.color.z-input.b)*colorScale,input.a+(color.alpha-input.a)*colorScale);
        value.color=packFast ? pack_bounded_particle_color(output) : output.get();

        pVector diff(size.size-value.size);
        diff.x*=sizeScaleX;
        diff.y*=sizeScaleY;
        diff.z*=sizeScaleZ;
        value.size+=diff;
    }
    if(xr_fast_particle_color_enabled){
        if(packFast)packedParticleColors+=effect->p_count;
        else stockParticleColors+=effect->p_count;
    }
}

static void initialize_color_size_test(ParticleEffect& effect,u32 count,u32 seed)
{
    initialize_test_particles(effect,count,seed);
    for(u32 i=0;i<count;++i){
        Particle& value=effect.particles[i];
        const u32 code=(i+1)*1664525u+seed*1013904223u;
        value.color=code^(code>>13);
        value.size.set(float(code&127)*0.0625f,-float((code>>7)&255)*0.03125f,float((code>>15)&63));
    }
}

static void initialize_color_size_actions(PATargetColor& color,PATargetSize& size,u32 seed)
{
    color.color.set(float(seed&31)*0.03125f,float((seed>>3)&31)*0.03125f,float((seed>>6)&31)*0.03125f);
    color.alpha=float((seed>>9)&31)*0.03125f;
    color.scale=0.125f+float(seed&7)*0.5f;
    size.size.set(float(seed&63), -float((seed>>3)&63)*0.5f,0.25f);
    size.scale.set(0.5f+float(seed&15)*0.125f,2.5f,float((seed>>2)&3)*0.125f);
}

static u64 measure_color_size(ParticleEffect& particles,PATargetColor& color,PATargetSize& size,bool fused,u32 count)
{
    initialize_color_size_test(particles,count,730);
    LARGE_INTEGER begin,end;
    QueryPerformanceCounter(&begin);
    if(fused){
        for(unsigned i=0;i<4096;++i)xr_particle_color_size(&particles,color,size,0.033f);
    }else{
        for(unsigned i=0;i<4096;++i){
            color.Execute(&particles,0.033f);
            size.Execute(&particles,0.033f);
        }
    }
    QueryPerformanceCounter(&end);
    return end.QuadPart-begin.QuadPart;
}

extern "C" bool xr_verify_particle_color_size(u64* proof)
{
    ParticleEffect stock(96),trial(96);
    PATargetColor color;
    PATargetSize size;
    if(!stock.particles || !trial.particles)return false;

    const unsigned counts[]={0,1,2,3,7,17,32,63,95,96};
    const float steps[]={0.f,0.033f,-0.0625f,0.25f,0.5f,1.f};
    u32 differences=0,particles=0;
    for(u32 seed=0;seed<4096;++seed){
        const unsigned count=counts[seed%_countof(counts)];
        const float dt=steps[(seed/7)%_countof(steps)];
        initialize_color_size_actions(color,size,seed);
        initialize_color_size_test(stock,count,seed);
        initialize_color_size_test(trial,count,seed);
        color.Execute(&stock,dt);
        size.Execute(&stock,dt);
        xr_particle_color_size(&trial,color,size,dt);
        if(stock.p_count!=trial.p_count || memcmp(stock.particles,trial.particles,96*sizeof(Particle)))++differences;
        particles+=count;
    }
    proof[0]=4096;proof[1]=particles;proof[2]=differences;
    initialize_color_size_actions(color,size,730);
    for(unsigned pair=0;pair<6;++pair){
        const unsigned count=pair<2 ? 8 : pair<4 ? 32 : 96;
        if(pair&1){
            proof[5+3*pair]=measure_color_size(trial,color,size,true,count);
            proof[4+3*pair]=measure_color_size(stock,color,size,false,count);
        }else{
            proof[4+3*pair]=measure_color_size(stock,color,size,false,count);
            proof[5+3*pair]=measure_color_size(trial,color,size,true,count);
        }
        proof[3+3*pair]=count;
        if(memcmp(stock.particles,trial.particles,96*sizeof(Particle)))++differences;
    }
    proof[2]=differences;
    return differences==0;
}
