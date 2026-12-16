#pragma once

// Called only at level teardown, after objects have been removed.
static bool xbox_release_unused_model_bases()
{
    if (!strstr(Core.Params, "-noprefetch"))
        return false;
    if (strstr(Core.Params, "-level_preview"))
        return true;
    string_path filename;
    if (!FS.exist(filename, "$game_config$", "xbox360_alife.ltx"))
        return false;
    CInifile profile(filename, TRUE);
    LPCSTR section = "model_pool";
    LPCSTR key = "release_unused_on_unload";
    return profile.section_exist(section) && profile.line_exist(section, key) && profile.r_bool(section, key);
}
