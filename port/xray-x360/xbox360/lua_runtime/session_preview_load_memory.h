// Included inside the automatic preview driver's anonymous namespace.
// The caller owns the startup journal lock. Never call Msg from its callback.
unsigned transition_visit;
bool trace_army_load = false;
void set_transition_visit(unsigned visit,LPCSTR name)
{
    enter();
    transition_visit = visit;
    trace_army_load = !strcmp(name,"l07_military");
    leave();
}

void sample_transition_message(LPCSTR message)
{
    if (!trace_army_load || journal==INVALID_HANDLE_VALUE) return;
    LPCSTR phase;
    if (!strcmp(message,"- Disconnect")) phase="disconnect";
    else if (!strncmp(message,"XBOX_HW_RESET_BEGIN ",20)) phase="reset_begin";
    else if (!strncmp(message,"XBOX_CFORM_BUILD_BEGIN ",23)) phase="cform_begin";
    else if (!strncmp(message,"XBOX_DETAIL_UNPACK_BEGIN ",25)) phase="detail_begin";
    else if (!strcmp(message,"XBOX_DETAIL_UNPACK_END")) phase="detail_end";
    else return;
    MEMORYSTATUS system={sizeof(MEMORYSTATUS)};
    GlobalMemoryStatus(&system);
    xr_native_core_stats core;
    xr_native_core_memory_snapshot(core);
    char row[200];
    int n=sprintf_s(row,"ARMY_LOAD visit=%u phase=%s free_bytes=%u core_live=%I64u blocks=%I64u\r\n",
        transition_visit,phase,unsigned(system.dwAvailPhys),core.live_bytes,core.live_blocks);
    DWORD written=0;
    if(n<=0 || !WriteFile(journal,row,DWORD(n),&written,NULL) || written!=DWORD(n) || !FlushFileBuffers(journal))
        stage_error=true;
}

void write_load_memory(LPCSTR event)
{
    if(startup_log==INVALID_HANDLE_VALUE)return;
    MEMORYSTATUS system={sizeof(MEMORYSTATUS)};
    GlobalMemoryStatus(&system);
    xr_native_core_stats core;
    xr_native_core_memory_snapshot(core);
    char row[256];
    sprintf_s(row,"LOAD_MEMORY event=%s free_bytes=%u core_live=%I64u core_peak=%I64u blocks=%I64u",
        event,unsigned(system.dwAvailPhys),core.live_bytes,core.peak_bytes,core.live_blocks);
    write_startup_line(row);
}

void sample_loading_message(LPCSTR message)
{
    static unsigned phase=0;
    static bool actor_motions=false;
    if(strstr(message,"* phase cmem:")==message){
        char name[32];
        sprintf_s(name,"phase_%02u_end",++phase);
        write_load_memory(name);
    }else if(strstr(message,"APPLICATION_APP_START ")==message)write_load_memory("app_start");
    else if(strstr(message,"XBOX_CFORM_BUILD_BEGIN ")==message)write_load_memory("cform_begin");
    else if(strstr(message,"XBOX_CFORM_BUILD_DONE ")==message)write_load_memory("cform_done");
    else if(strstr(message,"* t-report - lmap:")==message)write_load_memory("textures_uploaded");
    else if(strstr(message,"* [xbox360 GlobalMemoryStatus API]")==message)write_load_memory("client_sync");
    else if(strstr(message,"~ OMF preflight begin:")==message){
        actor_motions=strstr(message,"actors\\stalker_animation.omf")!=NULL;
        if(actor_motions)write_load_memory("actor_omf_open");
    }else if(actor_motions){
        if(strstr(message,"~ OMF identity ready:")==message)write_load_memory("actor_preflight_done");
        else if(!strcmp(message,"~ OMF definitions ready"))write_load_memory("actor_definitions_done");
        else if(strstr(message,"OMF_KEYS ")==message)write_load_memory(message+9);
    }
}
