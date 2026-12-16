    string_path requested;
    if (save_name && *save_name) {
        if (strlen(save_name)+strlen(SAVE_EXTENSION)>=sizeof(requested)) {
            Msg("! XBOX_SAVE_FAILED stage=name_length");
            return;
        }
        if (sprintf_s(requested,"%s%s",save_name,SAVE_EXTENSION)<0) return;
    } else {
        strcpy_s(requested,m_save_name);
        if (!*requested) { Msg("! XBOX_SAVE_FAILED stage=name"); return; }
    }

    string_path path, raw_name, pending_name, folder;
    FS_Path* saves=FS.get_path("$game_saves$");
    const size_t path_size=strlen(saves->m_Path);
    if (path_size+strlen(requested)>=sizeof(path) || path_size+sizeof(".xrsave-new.tmp")>sizeof(path)) {
        Msg("! XBOX_SAVE_FAILED stage=path_length");
        return;
    }
    FS.update_path(path,"$game_saves$",requested);
    xr_strlwr(path);
    FS.update_path(raw_name,"$game_saves$",".xrsave-raw.tmp");
    FS.update_path(pending_name,"$game_saves$",".xrsave-new.tmp");
    strcpy_s(folder,saves->m_Path);
    const size_t folder_size=strlen(folder);
    if (folder_size && folder[folder_size-1]=='\\') folder[folder_size-1]=0;
    if (!CreateDirectoryA(folder,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS) {
        Msg("! XBOX_SAVE_FAILED stage=directory error=%u",unsigned(GetLastError()));
        return;
    }

    xr_alife_slice_before_save(this);
    const u32 free_before=xbox_save_spool::available();
    const u32 reclaimed=xr_menu_cell_reclaim_xbox?xr_menu_cell_reclaim_xbox(24u*1024*1024):0;
    Msg("XBOX_SAVE_MEMORY stage=begin free=%u after_reclaim=%u reclaimed=%u",
        free_before,xbox_save_spool::available(),reclaimed);
    xbox_save_spool::temporary_file raw(raw_name);
    if (!raw.valid()) { Msg("! XBOX_SAVE_FAILED stage=raw_open error=%u",unsigned(GetLastError())); return; }
    u32 source_count=0;
    {
        xbox_save_spool::writer stream(raw);
        header().save(stream);
        time_manager().save(stream);
        spawns().save(stream);
        objects().save(stream);
        registry().save(stream);
        source_count=stream.tell();
        if (!stream.flush() || !source_count) {
            Msg("! XBOX_SAVE_FAILED stage=serialize error=%u",unsigned(GetLastError()));
            return;
        }
    }
    Msg("XBOX_SAVE_MEMORY stage=serialized raw=%u free=%u",source_count,xbox_save_spool::available());
    xbox_save_spool::temporary_file pending(pending_name);
    if (!xbox_save_spool::encode(raw,pending,source_count,ALIFE_VERSION)) {
        Msg("! XBOX_SAVE_FAILED stage=encode error=%u",unsigned(GetLastError()));
        return;
    }
    raw.discard();
    u32 published_bytes=0;
    if (!pending.length(published_bytes) || !pending.publish(path)) {
        Msg("! XBOX_SAVE_FAILED stage=publish error=%u",unsigned(GetLastError()));
        return;
    }
    saves->m_Flags.set(FS_Path::flNeedRescan,TRUE);
    FS.rescan_pathes();
    const int registered=FS.file_length(path);
    if (registered<0 || u32(registered)!=published_bytes) {
        Msg("! XBOX_SAVE_FAILED stage=register bytes=%u registered=%d",published_bytes,registered);
        return;
    }
    Msg("XBOX_SAVE_REGISTRY bytes=%u",published_bytes);
    if (update_name) strcpy_s(m_save_name,requested);
    strcpy_s(g_last_saved_game,save_name && *save_name ? save_name : requested);
    if (!save_name || !*save_name) {
        const size_t length=strlen(g_last_saved_game), extension=strlen(SAVE_EXTENSION);
        if (length>=extension) g_last_saved_game[length-extension]=0;
    }
    Msg("* Game %s is successfully saved to file '%s'",requested,path);
    Msg("XBOX_SAVE_MEMORY stage=published raw=%u free=%u",source_count,xbox_save_spool::available());
