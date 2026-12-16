#pragma once

// The mixer owns two displayed textures and the following weather texture.
// Resolve by descriptor names so weather effects and mod-defined cycles share this path.
extern "C" void xr_weather_acquire_ticks(long long ticks);
namespace xbox_weather_window {
static ref_texture acquire(const ref_texture& prior, const shared_str& name)
{
    ref_texture texture;
    if (!name.size()) return texture;
    if (prior && prior->cName==name) return prior;
    LARGE_INTEGER start,end; QueryPerformanceCounter(&start);
    texture.create(name.c_str());
    if (texture && !texture->flags.bLoaded) texture->Load();
    QueryPerformanceCounter(&end); xr_weather_acquire_ticks(end.QuadPart-start.QuadPart);
    return texture;
}

static void bind_pair(STextureList& pair, ref_texture& ahead,
    const shared_str& first_name, const shared_str& second_name, const shared_str& next_name)
{
    if (pair.size()!=2) {
        const std::pair<u32,ref_texture> empty=mk_pair(u32(0),ref_texture(0));
        pair.resize(2,empty);
        pair[1].first=1;
    }
    if (pair[0].second && pair[0].second->cName==first_name &&
        pair[1].second && pair[1].second->cName==second_name &&
        ahead && ahead->cName==next_name) return;
    // Keep old owners alive during a swap, including when both stages share a texture.
    ref_texture first=acquire(pair[0].second,first_name);
    ref_texture second=acquire(pair[1].second,second_name);
    ref_texture next=acquire(ahead,next_name);
    first.swap(pair[0].second);
    second.swap(pair[1].second);
    next.swap(ahead);
}

static void update(CEnvironment& environment, CEnvDescriptorMixer& mixer,
    const CEnvDescriptor& first, const CEnvDescriptor& second)
{
    CEnvironment::EnvVec& cycle=*environment.CurrentWeather;
    CEnvironment::EnvIt it=std::upper_bound(cycle.begin(),cycle.end(),
        &second,CEnvironment::sort_env_pred);
    const CEnvDescriptor& next=*(it==cycle.end()?cycle.front():*it);
    bind_pair(mixer.sky_r_textures,mixer.sky_texture,
        first.sky_texture_name,second.sky_texture_name,next.sky_texture_name);
    bind_pair(mixer.sky_r_textures_env,mixer.sky_texture_env,
        first.sky_texture_env_name,second.sky_texture_env_name,next.sky_texture_env_name);
    bind_pair(mixer.clouds_r_textures,mixer.clouds_texture,
        first.clouds_texture_name,second.clouds_texture_name,next.clouds_texture_name);
}
}

