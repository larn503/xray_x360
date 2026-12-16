extern "C" bool xr_fast_particle_color_enabled;
__declspec(thread) static u64 packedParticleColors;
__declspec(thread) static u64 stockParticleColors;

extern "C" void xr_reset_particle_color_counters()
{
    packedParticleColors=stockParticleColors=0;
}

extern "C" void xr_get_particle_color_counters(u64* values)
{
    values[0]=packedParticleColors;
    values[1]=stockParticleColors;
}

static inline bool color_action_unit_range(const PATargetColor& action,float scale)
{
    const float parameters[5]={action.color.x,action.color.y,action.color.z,action.alpha,scale};
    u32 bits[5];
    memcpy(bits,parameters,sizeof(bits));
    const u32 one=0x3f800000u;
    return bits[0]<=one && bits[1]<=one && bits[2]<=one && bits[3]<=one && bits[4]<=one;
}

// Particle inputs are unpacked bytes in [0,1]. When both the target and
// the interpolation factor are in [0,1], every scaled output is in [0,255].
static inline u32 pack_bounded_particle_color(const Fcolor& color)
{
    return color_rgba(u32(color.r*255.f),u32(color.g*255.f),u32(color.b*255.f),u32(color.a*255.f));
}

static bool update_particle_color(ParticleEffect& effect,const PATargetColor& action,float dt)
{
    const float scale=action.scale*dt;
    if(!color_action_unit_range(action,scale)){
        stockParticleColors+=effect.p_count;
        return false;
    }
    for(u32 i=0;i<effect.p_count;++i){
        Particle& value=effect.particles[i];
        Fcolor input,output;
        input.set(value.color);
        output.set(input.r+(action.color.x-input.r)*scale,input.g+(action.color.y-input.g)*scale,
            input.b+(action.color.z-input.b)*scale,input.a+(action.alpha-input.a)*scale);
        value.color=pack_bounded_particle_color(output);
    }
    packedParticleColors+=effect.p_count;
    return true;
}
