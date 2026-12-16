#include "../../xrCore/xrCore.h"
#include "session_settings_values.h"

int main() {
    FILE* output=fopen("session_settings_reference.txt","wb");if(!output)return 20;
    bool good=true;
    for(u32 cycle=0;cycle<2;++cycle) {
        Core._initialize("session_settings_reference",NULL,TRUE,"settings_fs.ltx");
        string_path path;FS.update_path(path,"$game_config$","system.ltx");
        CInifile* system=xr_new<CInifile>(path,TRUE);
        FS.update_path(path,"$game_config$","game.ltx");
        CInifile* game=xr_new<CInifile>(path,TRUE);
        const bool fields=system->line_exist("script","current_server_entity_version")&&system->line_exist("actor","class")&&system->line_exist("actor","script_binding");
        const SettingsValues a=settings_values(*system),b=settings_values(*game);
        char cls[9]="missing";if(fields)CLSID2TEXT(system->r_clsid("actor","class"),cls);
        fprintf(output,"VALUES cycle=%u system_sections=%u system_items=%u system_digest=%08x game_sections=%u game_items=%u game_digest=%08x version=%u actor_class=%s actor_binding=%s\n",cycle,a.sections,a.items,a.digest,b.sections,b.items,b.digest,fields?system->r_u16("script","current_server_entity_version"):0,cls,fields?system->r_string("actor","script_binding"):"missing");
        good=good&&a.sections>0&&b.sections>0&&fields;
        xr_delete(system);xr_delete(game);Core._destroy();
        const bool clear=!xr_FS&&!xr_EFS&&!g_pStringContainer&&!g_pSharedMemoryContainer&&!LogFile;
        fprintf(output,"CLEANUP cycle=%u clear=%u\n",cycle,clear?1:0);good=good&&clear;
    }
    fprintf(output,"REFERENCE %s cycles=2\n",good?"PASS":"FAIL");fclose(output);return good?0:7;
}
