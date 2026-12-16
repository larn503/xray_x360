#include "../xrCore/xrCore.h"
#include "application_settings_xbox.h"

#ifdef _XBOX
// Native monolithic owner of the original application's game settings.
// pSettings remains owned by xrCore/Xr_ini.cpp, as on Windows.
CInifile* pGameIni = NULL;
// Actual task globals own no Core resources before application initialization.
shared_str g_active_task_id;
u16 g_active_task_objective_id = u16(-1);

const char* xr_settings_status_name(XrSettingsStatus status) {
    switch(status) {
    case xr_settings_ready: return "ready";
    case xr_settings_fs_not_ready: return "fs_not_ready";
    case xr_settings_alias_missing: return "alias_missing";
    case xr_settings_already_loaded: return "already_loaded";
    case xr_settings_system_missing: return "system_missing";
    case xr_settings_system_empty: return "system_empty";
    case xr_settings_game_missing: return "game_missing";
    case xr_settings_game_empty: return "game_empty";
    }
    return "invalid_status";
}

XrSettingsStatus xr_settings_initialize() {
    if(pSettings || pGameIni) return xr_settings_already_loaded;
    if(!xr_FS || !FS.m_Flags.is(CLocatorAPI::flReady)) return xr_settings_fs_not_ready;
    if(!FS.path_exist("$game_config$")) return xr_settings_alias_missing;
    string_path path;FS.update_path(path,"$game_config$","system.ltx");
    if(!FS.exist(path)) return xr_settings_system_missing;
    CInifile* system=xr_new<CInifile>(path,TRUE);
    if(system->sections().empty()) {xr_delete(system);return xr_settings_system_empty;}
    FS.update_path(path,"$game_config$","game.ltx");
    if(!FS.exist(path)) {xr_delete(system);return xr_settings_game_missing;}
    CInifile* game=xr_new<CInifile>(path,TRUE);
    if(game->sections().empty()) {
        xr_delete(game);xr_delete(system);return xr_settings_game_empty;
    }
    g_active_task_id="";g_active_task_objective_id=u16(-1);
    pSettings=system;pGameIni=game;
    Msg("* Application settings ready: system=%u game=%u",u32(system->sections().size()),u32(game->sections().size()));
    return xr_settings_ready;
}

void InitSettings() {
    const XrSettingsStatus status=xr_settings_initialize();
    R_ASSERT2(status==xr_settings_ready,xr_settings_status_name(status));
}

void destroySettings() {
    // Called after game/VM shutdown and before Core destruction.
    g_active_task_id=shared_str();g_active_task_objective_id=u16(-1);
    xr_delete(pSettings);xr_delete(pGameIni);
}
#endif
