#pragma once
#include <xgraphics.h>
#include "texture_format_discovery.h"

// One CEnvironment owns the level weather. Extra texture references are scoped
// to that level and dropped before device destruction. The mixer retains its
// ordinary ownership of the currently displayed textures.
namespace weather_texture_reserve {
struct Reserve {
    CEnvironment* environment;
    xr_vector<ref_texture> effects, returning;
    u32 effect_limit, return_limit, free_floor, effect_bytes, return_bytes;
    u32 returns, peak_return;
    bool in_effect;
    Reserve() : environment(0), effect_limit(0), return_limit(0), free_floor(0),
        effect_bytes(0), return_bytes(0), returns(0), peak_return(0), in_effect(false) {}
};
static Reserve* reserve = 0;

static u32 setting(CInifile& config, LPCSTR key)
{
    if (!config.line_exist("weather",key)) return 0;
    const s32 kib = config.r_s32("weather",key);
    return kib > 0 && kib <= 512*1024 ? u32(kib)*1024 : 0;
}

static bool contains(const xr_vector<ref_texture>& list, const ref_texture& texture)
{
    for (u32 i=0; i<list.size(); ++i)
        if (list[i]==texture) return true;
    return false;
}

static bool retain(xr_vector<ref_texture>& list, const ref_texture& texture, u32 limit, u32& used)
{
    if (!texture || !texture->pSurface || contains(list,texture)) return false;
    UINT base=0, base_size=0, mips=0, mip_size=0;
    XGGetTextureLayout(texture->pSurface,&base,&base_size,NULL,NULL,1,&mips,&mip_size,NULL,NULL,1);
    const u64 bytes=u64(base_size)+mip_size;
    if (!bytes || bytes>limit-used) return false;
    list.push_back(texture);
    used+=u32(bytes);
    return true;
}

struct Frequency {
    shared_str name;
    u32 count;
};
static bool frequent_first(const Frequency& a,const Frequency& b)
{
    if (a.count!=b.count) return a.count>b.count;
    return xr_strcmp(a.name.c_str(),b.name.c_str())<0;
}

static const CLocatorAPI::file* dds_source(const shared_str& name)
{
    string_path path;
    if (name.size()+8>=sizeof(path) || xr_texture_format::discover(FS,*name,path)!=xr_texture_format::regular) return 0;
    const CLocatorAPI::file* file=0;
    if (FS.path_exist("$level$")) file=FS.exist(path,"$level$",*name,".dds");
    if (!file && FS.path_exist("$game_saves$")) file=FS.exist(path,"$game_saves$",*name,".dds");
    return file ? file : FS.exist(path,"$game_textures$",*name,".dds");
}

static void warm_effects(CEnvironment& environment)
{
    if (!reserve || reserve->environment!=&environment || !reserve->effect_limit || !reserve->effects.empty()) return;
    xr_map<shared_str,u32> uses;
    for (CEnvironment::EnvsMapIt cycle=environment.WeatherFXs.begin(); cycle!=environment.WeatherFXs.end(); ++cycle) {
        const CEnvironment::EnvVec& entries=cycle->second;
        for (u32 i=0;i<entries.size();++i) {
            const CEnvDescriptor& d=*entries[i];
            if (d.sky_texture_name.size()) ++uses[d.sky_texture_name];
            if (d.sky_texture_env_name.size()) ++uses[d.sky_texture_env_name];
            if (d.clouds_texture_name.size()) ++uses[d.clouds_texture_name];
        }
    }
    xr_vector<Frequency> names;
    for (xr_map<shared_str,u32>::iterator it=uses.begin();it!=uses.end();++it) {
        Frequency entry={it->first,it->second};
        names.push_back(entry);
    }
    std::sort(names.begin(),names.end(),frequent_first);
    LARGE_INTEGER start,end,frequency;
    QueryPerformanceCounter(&start);
    for (u32 i=0;i<names.size();++i) {
        const shared_str& name=names[i].name;
        const CLocatorAPI::file* file=dds_source(name);
        if (!file || file->size_real<128 || file->size_real-128>reserve->effect_limit-reserve->effect_bytes) continue;
        MEMORYSTATUS memory={sizeof(memory)};
        GlobalMemoryStatus(&memory);
        if (memory.dwAvailPhys < u64(reserve->free_floor)+3ull*file->size_real+1048576) continue;
        ref_texture texture;
        texture.create(name.c_str());
        if (texture && !texture->flags.bLoaded) texture->Load();
        retain(reserve->effects,texture,reserve->effect_limit,reserve->effect_bytes);
    }
    QueryPerformanceCounter(&end);
    QueryPerformanceFrequency(&frequency);
    Msg("WEATHER_RESERVE_WARM unique=%u retained=%u bytes=%u limit=%u ticks=%I64d hz=%I64d",
        names.size(),reserve->effects.size(),reserve->effect_bytes,reserve->effect_limit,end.QuadPart-start.QuadPart,frequency.QuadPart);
}

static void leave_level()
{
    if (reserve) {
        Msg("WEATHER_RESERVE_RELEASE effects=%u return_bytes=%u returns=%u peak_return=%u limit=%u",
            reserve->effect_bytes,reserve->return_bytes,reserve->returns,reserve->peak_return,reserve->return_limit);
        xr_delete(reserve);
    }
}
static void enter_level(CEnvironment& environment)
{
    leave_level();
    string_path path;
    if (!FS.exist(path,"$game_config$","xbox360_weather_residency.ltx")) return;
    CInifile config(path,TRUE,TRUE,FALSE);
    reserve=xr_new<Reserve>();
    reserve->environment=&environment;
    reserve->effect_limit=setting(config,"effect_kib");
    reserve->return_limit=setting(config,"return_kib");
    reserve->free_floor=setting(config,"free_floor_kib");
    warm_effects(environment);
}
static void device_lost()
{
    if (!reserve) return;
    reserve->effects.clear();
    reserve->returning.clear();
    reserve->effect_bytes=reserve->return_bytes=0;
    reserve->in_effect=false;
}

static void remember(const ref_texture& texture)
{
    if (texture && !contains(reserve->effects,texture))
        retain(reserve->returning,texture,reserve->return_limit,reserve->return_bytes);
}
static void before_mix(CEnvironment& environment, CEnvDescriptorMixer& mixer)
{
    if (!reserve || !environment.bWFX || reserve->in_effect) return;
    reserve->in_effect=true;
    for (u32 i=0;i<mixer.sky_r_textures.size();++i) remember(mixer.sky_r_textures[i].second);
    for (u32 i=0;i<mixer.sky_r_textures_env.size();++i) remember(mixer.sky_r_textures_env[i].second);
    for (u32 i=0;i<mixer.clouds_r_textures.size();++i) remember(mixer.clouds_r_textures[i].second);
    remember(mixer.sky_texture);
    remember(mixer.sky_texture_env);
    remember(mixer.clouds_texture);
}
static void after_mix(CEnvironment& environment)
{
    if (!reserve || environment.bWFX || !reserve->in_effect) return;
    // The resumed cycle has finished taking its own references.
    ++reserve->returns;
    if (reserve->return_bytes>reserve->peak_return) reserve->peak_return=reserve->return_bytes;
    reserve->returning.clear();
    reserve->return_bytes=0;
    reserve->in_effect=false;
}
}
