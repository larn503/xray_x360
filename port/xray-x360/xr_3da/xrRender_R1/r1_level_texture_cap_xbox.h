#pragma once

// Only inspect the level's optional rules when creating a DDS owned by that
// level. Global materials and ordinary frame rendering do not open the file.
static unsigned xr_level_texture_cap(LPCSTR name, LPCSTR resolved)
{
    if (!FS.path_exist("$level$")) return 0;
    LPCSTR directory = FS.get_path("$level$")->m_Path;
    if (!directory || !*directory || _strnicmp(resolved, directory, strlen(directory))) return 0;
    const char* file = "xbox360_texture_caps.ltx";
    if (!FS.exist("$level$", file)) return 0;
    IReader* reader = FS.r_open("$level$", file);
    if (!reader) return 0;
    unsigned cap = 0;
    {
        CInifile rules(reader);
        const char* section = "max_dimension";
        if (rules.section_exist(section) && rules.line_exist(section, name)) {
            LPCSTR value = rules.r_string(section, name);
            if (value && *value && strlen(value) <= 4 && strspn(value, "0123456789") == strlen(value))
                cap = unsigned(atoi(value));
            if (cap < 4 || cap > 2048 || (cap & (cap-1))) {
                Msg("! R1_LEVEL_MIP invalid cap for %s", name);
                cap = 0;
            }
        }
    }
    FS.r_close(reader);
    return cap;
}
