#include "spatial_level_profile.h"

namespace {
SpatialLevelProfile level_profile;
bool level_profile_active;
float level_cell_inner;

bool spatial_profile_managed()
{
    return !strstr(Core.Params, "-r1_fog_benchmark") || strstr(Core.Params, "-r1_spatial_config");
}

bool read_distance(CInifile& ini, const char* level, const char* key, float min, float max, float& out)
{
    if (!ini.line_exist(level, key))
        return false;
    const char* value = ini.r_string(level, key);
    if (!value || !*value || strspn(value, "0123456789.") != strlen(value))
        return false;
    char* last = 0;
    const double parsed = strtod(value, &last);
    if (last == value || *last || parsed < min || parsed > max)
        return false;
    out = float(parsed);
    return true;
}

bool read_banks(CInifile& ini, const char* level, const char* key, unsigned max, unsigned& out)
{
    float number;
    if (!read_distance(ini, level, key, 2.f, float(max), number) || number != float(unsigned(number)))
        return false;
    out = unsigned(number);
    return true;
}

void spatial_profile_load()
{
    level_profile_active = false;
    level_cell_inner = 0.f;
    if (!spatial_profile_managed())
        return;
    string256 level;
    const char* name = pApp && pApp->Level_Current < pApp->Levels.size()
        ? pApp->Levels[pApp->Level_Current].folder : "";
    strcpy_s(level, sizeof(level), name);
    const size_t length = strlen(level);
    if (length && (level[length - 1] == '\\' || level[length - 1] == '/'))
        level[length - 1] = 0;
    _strlwr(level);
    const char* filename = "xbox360_spatial_fog.ltx";
    IReader* file = FS.exist("$game_config$", filename) ? FS.r_open("$game_config$", filename) : 0;
    if (!file) {
        Msg("XBOX_SPATIAL_PROFILE level=%s mode=resident reason=missing_file", level);
        return;
    }
    bool present;
    {
        CInifile ini(file);
        present = ini.section_exist(level);
        SpatialLevelProfile& p = level_profile;
        const bool cells = present && ini.line_exist(level, "cell_inner_m");
        const bool cell_valid = !cells || read_distance(ini, level, "cell_inner_m", 48.f, 256.f, level_cell_inner);
        level_profile_active = present && cell_valid &&
            read_distance(ini, level, "visibility_scale", .10f, .70f, p.scale) &&
            read_distance(ini, level, "fade_m", 2.f, 40.f, p.fade) &&
            read_distance(ini, level, "inner_m", 48.f, 256.f, p.inner) &&
            read_distance(ini, level, "preload_m", (cells ? level_cell_inner : p.inner) + 4.f, 288.f, p.preload) &&
            read_distance(ini, level, "retain_m", p.preload + 4.f, 320.f, p.retain) &&
            read_distance(ini, level, "refresh_m", 2.f, 16.f, p.refresh) &&
            read_banks(ini, level, "vertex_banks", vertex_residency::bankLimit, p.vertex_banks) &&
            read_banks(ini, level, "index_banks", index_residency::bankLimit, p.index_banks);
    }
    FS.r_close(file);
    if (level_profile_active) {
        const SpatialLevelProfile& p = level_profile;
        Msg("XBOX_SPATIAL_PROFILE level=%s mode=panorama scale=%.3f fade=%.2f inner=%.2f preload=%.2f retain=%.2f refresh=%.2f vb=%u ib=%u",
            level, p.scale, p.fade, p.inner, p.preload, p.retain, p.refresh, p.vertex_banks, p.index_banks);
        if (level_cell_inner)
            Msg("R1_CELL_PROFILE level=%s side=24 inner=%.2f preload=%.2f retain=%.2f fog_guard=%.2f",
                level, level_cell_inner, p.preload, p.retain, p.inner);
    } else {
        Msg("XBOX_SPATIAL_PROFILE level=%s mode=resident reason=%s", level, present ? "invalid_section" : "missing_section");
    }
}
}

const SpatialLevelProfile* xr_spatial_level_profile()
{
    return level_profile_active ? &level_profile : 0;
}
