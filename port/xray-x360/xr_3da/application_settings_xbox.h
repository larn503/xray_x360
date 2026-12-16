#pragma once
#ifdef _XBOX
enum XrSettingsStatus {
    xr_settings_ready,
    xr_settings_fs_not_ready,
    xr_settings_alias_missing,
    xr_settings_already_loaded,
    xr_settings_system_missing,
    xr_settings_system_empty,
    xr_settings_game_missing,
    xr_settings_game_empty
};
XrSettingsStatus xr_settings_initialize();
const char* xr_settings_status_name(XrSettingsStatus status);
void InitSettings();
void destroySettings();
extern class CInifile* pGameIni;
#endif
