static u64 measure_particle_color_pack(PATargetColor& action,ParticleEffect& effect,unsigned count,bool fast)
{
    initialize_color_size_test(effect,count,445);
    xr_fast_particle_color_enabled=fast;
    LARGE_INTEGER begin,end;
    QueryPerformanceCounter(&begin);
    for(unsigned i=0;i<4096;++i)action.Execute(&effect,0.033f);
    QueryPerformanceCounter(&end);
    return end.QuadPart-begin.QuadPart;
}

extern "C" bool xr_verify_live_color_pack(u64* result)
{
    const bool enabled=xr_fast_particle_color_enabled;
    ParticleEffect stock(96),trial(96);
    if(!stock.particles || !trial.particles)return false;

    const u32 counts[]={0,1,2,3,7,17,32,63,95,96};
    const float steps[]={0.f,0.033f,0.05f,0.125f,0.25f,1.f};
    PATargetColor color;
    PATargetSize size;
    unsigned differences=0,particles=0;
    xr_reset_particle_color_counters();
    for(unsigned i=0;i<4096;++i){
        const unsigned count=counts[i%_countof(counts)];
        initialize_color_size_actions(color,size,i);
        if(i%5==0)color.color.x=-0.5f;
        if(i%7==0)color.alpha=1.25f;
        const float dt=steps[(i/7)%_countof(steps)];
        initialize_color_size_test(stock,count,i);
        initialize_color_size_test(trial,count,i);
        xr_fast_particle_color_enabled=false;
        color.Execute(&stock,dt);
        if(i&1)size.Execute(&stock,dt);
        xr_fast_particle_color_enabled=true;
        if(i&1)xr_particle_color_size(&trial,color,size,dt);
        else color.Execute(&trial,dt);
        if(stock.p_count!=trial.p_count || memcmp(stock.particles,trial.particles,96*sizeof(Particle)))++differences;
        particles+=count;
    }
    result[0]=4096;
    result[1]=particles;
    xr_get_particle_color_counters(result+3);

    initialize_color_size_actions(color,size,445);
    for(unsigned pair=0;pair<6;++pair){
        const unsigned count=pair<2 ? 8 : pair<4 ? 32 : 96;
        if(pair&1){
            result[7+3*pair]=measure_particle_color_pack(color,trial,count,true);
            result[6+3*pair]=measure_particle_color_pack(color,stock,count,false);
        }else{
            result[6+3*pair]=measure_particle_color_pack(color,stock,count,false);
            result[7+3*pair]=measure_particle_color_pack(color,trial,count,true);
        }
        result[5+3*pair]=count;
        if(memcmp(stock.particles,trial.particles,96*sizeof(Particle)))++differences;
    }
    result[2]=differences;
    xr_fast_particle_color_enabled=enabled;
    xr_reset_particle_color_counters();
    return differences==0 && result[3] && result[4] && result[3]+result[4]==particles;
}
