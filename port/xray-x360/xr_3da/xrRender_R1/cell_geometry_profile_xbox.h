#pragma once

#include "../../xrCore/xr_ini.h"

namespace r1_cell_cache {

struct CellProfile {
    u32 side, history_mib;
    float fog_end, fog_fade, load_radius, visible_radius, cell_fade, appear;
    bool enabled, diagnostic, radial_fog;
    CellProfile() : side(24), history_mib(12), fog_end(140),
        fog_fade(18), load_radius(0.f), visible_radius(0.f), cell_fade(18),
        appear(.45f), enabled(false), diagnostic(false), radial_fog(false) {}
};

static bool config_number(CInifile& ini, const char* section, const char* key, float& number)
{
    if (!ini.line_exist(section,key)) return true;
    const char* value = ini.r_string(section,key);
    char* end = 0;
    const double parsed = strtod(value,&end);
    if (end == value || *end || !_finite(parsed)) return false;
    number = float(parsed);
    return true;
}

static bool config_bool(CInifile& ini, const char* section, const char* key, bool& value)
{
    if (!ini.line_exist(section,key)) return true;
    const char* s = ini.r_string(section,key);
    if (!xr_strcmp(s,"true") || !xr_strcmp(s,"1")) value = true;
    else if (!xr_strcmp(s,"false") || !xr_strcmp(s,"0")) value = false;
    else return false;
    return true;
}

static bool apply_profile(CInifile& ini, const char* section, CellProfile& p)
{
    if (!ini.section_exist(section)) return true;
    float side = float(p.side), history = float(p.history_mib);
    if (!config_number(ini,section,"cell_m",side) || side < 12 || side > 96 || side != float(u32(side)) ||
        !config_number(ini,section,"history_mib",history) || history < 0 || history > 64 || history != float(u32(history)) ||
        !config_number(ini,section,"fog_end_m",p.fog_end) ||
        !config_number(ini,section,"fog_fade_m",p.fog_fade) ||
        !config_number(ini,section,"radius_m",p.load_radius) ||
        !config_number(ini,section,"radius_visible_m",p.visible_radius) ||
        !config_number(ini,section,"cell_fade_m",p.cell_fade) ||
        !config_number(ini,section,"cell_appear_s",p.appear) ||
        !config_bool(ini,section,"enabled",p.enabled) || !config_bool(ini,section,"diagnostic",p.diagnostic) ||
        !config_bool(ini,section,"radial_fog",p.radial_fog)) return false;
    p.side = u32(side);
    p.history_mib = u32(history);
    return true;
}

static bool profile(CInifile& ini, const char* map, CellProfile& p)
{
    if (!apply_profile(ini,"defaults",p) || !apply_profile(ini,map,p)) return false;
    if (p.visible_radius == 0.f) p.visible_radius = p.fog_end;
    if (p.load_radius == 0.f) p.load_radius = p.visible_radius;
    return _valid(p.fog_end) && p.fog_end >= 8 && p.fog_end <= 512 &&
        _valid(p.fog_fade) && p.fog_fade >= 1 && p.fog_fade < p.fog_end &&
        _valid(p.visible_radius) && p.visible_radius >= 8 &&
        _valid(p.load_radius) && p.load_radius >= p.visible_radius && p.load_radius <= 512 &&
        _valid(p.cell_fade) && p.cell_fade >= 0 && p.cell_fade <= p.visible_radius &&
        _valid(p.appear) && p.appear >= 0 && p.appear <= 5;
}

static bool read_profile(const char* folder, string256& name, CellProfile& p)
{
    const size_t size = strlen(folder);
    if (!size || size >= sizeof(name)) return false;
    strcpy_s(name,sizeof(name),folder);
    if (name[size-1] == '\\' || name[size-1] == '/') name[size-1] = 0;
    _strlwr(name);
    if (!*name || strspn(name,"abcdefghijklmnopqrstuvwxyz0123456789_-") != strlen(name)) return false;
    const char* config = "xbox360_cells.ltx";
    IReader* file = FS.exist("$game_config$",config) ? FS.r_open("$game_config$",config) : NULL;
    if (!file) return false;
    bool valid;
    {
        CInifile ini(file);
        valid = profile(ini,name,p);
    }
    FS.r_close(file);
    if (!valid) Msg("XCEL_PROFILE rejected level=%s file=%s",name,config);
    return valid && p.enabled;
}

} // namespace r1_cell_cache
