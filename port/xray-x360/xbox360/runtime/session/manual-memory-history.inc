    // Called with the free-memory value already sampled by the manual frame path.
    void manual_memory_history(CLevel& level, CActor& actor, u64 now, u32 available)
    {
        static u64 first, last;
        static u32 sequence, saved_free, window_low = u32(-1), seen_bands;
        static bool file_started;
        const u32 mib = 1024 * 1024;
        const u64 hz = frequency.QuadPart;
        if (!first) first = now;
        window_low = _min(window_low, available);
        const u64 since = now - last;
        const u32 bands = (window_low <= 32*mib ? 1u : 0u) |
                          (window_low <= 16*mib ? 2u : 0u) |
                          (window_low <= 8*mib ? 4u : 0u) |
                          (window_low <= 4*mib ? 8u : 0u);
        const u32 change = available > saved_free ? available - saved_free : saved_free - available;
        const bool threshold = (bands & ~seen_bands) != 0;
        if (last && (since < 5*hz || (!threshold && change < 8*mib && since < 30*hz)))
            return;
        const char* reason = !last ? "first" : threshold ? "low" : change >= 8*mib ? "change" : "period";
        last = now;

        xr_native_core_stats core;
        xr_native_core_memory_snapshot(core);
        const struct mallinfo game = dlmallinfo();
        u32 textures=0, texture_count=0, lightmaps=0, lightmap_count=0, cells[6];
        if (Device.Resources)
            Device.Resources->_GetMemoryUsage(textures,texture_count,lightmaps,lightmap_count);
        xr_cell_read_stats(cells);
        const u32 clients = level.Objects.o_count();
        u32 humans=0, mutants=0, dead=0;
        for (u32 i=0; i<clients; ++i) {
            CCustomMonster* npc = dynamic_cast<CCustomMonster*>(level.Objects.o_get_by_iterator(i));
            if (!npc) continue;
            if (!npc->g_Alive()) ++dead;
            else if (dynamic_cast<CAI_Stalker*>(npc)) ++humans;
            else ++mutants;
        }
        const Fvector& p = actor.Position();
        char owners[560];
        sdk_memory::format(owners);
        char vm[320];
        heap_regions::format(level,heap_regions::manual,vm);
        char cp[320]; core_pages::format(cp);
        char row[2000];
        const int length = sprintf_s(row,sizeof(row),
            "MEM seq=%u sec=%.3f frame=%u why=%s free=%u window_low=%u x=%.2f y=%.2f z=%.2f "
            "core=%I64u blocks=%I64u lua=%I64u tex=%u tex_n=%u lm=%u lm_n=%u "
            "game_used=%u game_heap=%u engine_used=%u engine_heap=%u r1_used=%u r1_heap=%u "
            "server=%u client=%u humans=%u mutants=%u dead_npc=%u cell_update=%u %s %s %s\r\n",
            sequence+1,double(now-first)/double(hz),Device.dwFrame,reason,available,window_low,p.x,p.y,p.z,
            core.live_bytes,core.live_blocks,resource_lua_bytes(),textures,texture_count,lightmaps,lightmap_count,
            u32(game.uordblks),u32(dlmalloc_footprint()),u32(xr_engine_dlmalloc_used_bytes()),u32(xr_engine_dlmalloc_footprint()),
            u32(xr_r1_dlmalloc_used_bytes()),u32(xr_r1_dlmalloc_footprint()),u32(ai().alife().objects().objects().size()),
            clients,humans,mutants,dead,cells[0],owners,vm,cp);
        HANDLE file = CreateFileA("game:\\session_memory.log",GENERIC_WRITE,FILE_SHARE_READ,NULL,
            file_started ? OPEN_EXISTING : CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        bool ok = false;
        if (file != INVALID_HANDLE_VALUE) {
            DWORD written = 0;
            ok = length > 0 && SetFilePointer(file,0,NULL,FILE_END) != INVALID_SET_FILE_POINTER &&
                WriteFile(file,row,DWORD(length),&written,NULL) && written == DWORD(length) && FlushFileBuffers(file);
            if (!CloseHandle(file)) ok = false;
        }
        if (!ok) {
            Msg("! Cordon manual memory sample could not be saved");
            return;
        }
        sdk_memory::write_sites(Device.dwFrame,reason);
        file_started = true;
        ++sequence;
        seen_bands |= bands;
        saved_free = available;
        window_low = u32(-1);
    }
