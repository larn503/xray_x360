#include "memory-route-frame-cost.inc"
    MemoryRouteFrameCost memory_route_frame_cost;

    void trim_game_arena_before_pda()
    {
        MEMORYSTATUS before={sizeof(before)},after={sizeof(after)};
        const u32 footprint_before=u32(dlmalloc_footprint());
        const struct mallinfo info_before=dlmallinfo();
        GlobalMemoryStatus(&before);
        LARGE_INTEGER start,finish;
        QueryPerformanceCounter(&start);
        const int trim=dlmalloc_trim(0);
        QueryPerformanceCounter(&finish);
        GlobalMemoryStatus(&after);
        const u32 footprint_after=u32(dlmalloc_footprint());
        const struct mallinfo info_after=dlmallinfo();
        char row[430];
        sprintf_s(row,sizeof(row),"CORDON_ROUTE_GAME_TRIM frame=%u result=%d footprint_before=%u footprint_after=%u used_before=%u used_after=%u top_before=%u top_after=%u free_before=%u free_after=%u ticks=%I64u hz=%I64u",
            Device.dwFrame,trim,footprint_before,footprint_after,u32(info_before.uordblks),u32(info_after.uordblks),
            u32(info_before.keepcost),u32(info_after.keepcost),u32(before.dwAvailPhys),u32(after.dwAvailPhys),
            finish.QuadPart-start.QuadPart,frequency.QuadPart);
        record("%s\n",row);
        enter();
        write_startup_line(row);
        leave();
    }

    struct MemoryRouteProbe {
        u32 visit, waypoint, age, pda_visit, pda_closed;
        u64 last_tick, window[149];
        bool traveling;
        Fvector origin;
        MemoryRouteProbe():visit(0),waypoint(0),age(0),pda_visit(0),pda_closed(0),traveling(false) {}
    } memory_route;

    void motion_residency_checkpoint(LPCSTR name)
    {
        xr_motion_residency_point=name;
        if (g_pMotionsContainer) g_pMotionsContainer->dump();
        if (g_pSharedMemoryContainer) g_pSharedMemoryContainer->dump();
        xr_motion_residency_point=0;
    }

    void motion_reclaim_checkpoint()
    {
        xr_native_core_stats before,after;
        xr_native_core_memory_snapshot(before);
        LARGE_INTEGER start,finish,frequency;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&start);
        if (g_pMotionsContainer) g_pMotionsContainer->clean(false);
        if (g_pSharedMemoryContainer) g_pSharedMemoryContainer->clean();
        QueryPerformanceCounter(&finish);
        xr_native_core_memory_snapshot(after);
        record("CORDON_MOTION_RECLAIM before=%I64u after=%I64u blocks_before=%I64u blocks_after=%I64u ticks=%I64u hz=%I64u\n",
            before.live_bytes,after.live_bytes,before.live_blocks,after.live_blocks,finish.QuadPart-start.QuadPart,frequency.QuadPart);
        motion_residency_checkpoint("after_reclaim");
    }

    void memory_route_point(LPCSTR name, CLevel* level, CActor* actor)
    {
        if (!gameplay_memory_probe) return;
        if (gameplay_route_trim_game && !memory_route.pda_visit && !strcmp(name,"pda_before"))
            trim_game_arena_before_pda();
        MEMORYSTATUS memory={sizeof(memory)};
        GlobalMemoryStatus(&memory);
        xr_native_core_stats core;
        xr_native_core_memory_snapshot(core);
        u32 texture=0,texture_count=0,lightmap=0,lightmap_count=0;
        if (Device.Resources) Device.Resources->_GetMemoryUsage(texture,texture_count,lightmap,lightmap_count);
        lua_State* shader=Device.Resources?Device.Resources->LSVM:NULL;
        const u32 shader_kib=shader?u32(lua_gc(shader,LUA_GCCOUNT,0)):0;
        const u32 server=g_ai_space && ai().get_alife()?u32(ai().alife().objects().objects().size()):0;
        const u32 client=level?level->Objects.o_count():0;
        Fvector p;
        p.set(0,0,0);
        if (actor) p=actor->Position();
        u32 cells[6];
        xr_cell_read_stats(cells);
        char row[650];
        sprintf_s(row,sizeof(row),"CORDON_MEMORY_POINT name=%s visit=%u waypoint=%u pda=%u frame=%u free=%u core=%I64u peak=%I64u blocks=%I64u errors=%u lua=%I64u shader_lua=%u textures=%u texture_count=%u lightmaps=%u lightmap_count=%u server=%u client=%u cell_updates=%u cell_reads=%u cell_evictions=%u x=%.3f y=%.3f z=%.3f",
            name,memory_route.visit,memory_route.waypoint,memory_route.pda_visit,Device.dwFrame,u32(memory.dwAvailPhys),
            core.live_bytes,core.peak_bytes,core.live_blocks,core.errors,resource_lua_bytes(),shader_kib*1024,
            texture,texture_count,lightmap,lightmap_count,server,client,cells[0],cells[1],cells[2],p.x,p.y,p.z);
        record("%s\n",row);
        enter();
        write_startup_line(row);
        leave();
        spawn_resources::Frame resources;
        take_spawn_resources(resources);
        print_spawn_resources(resources,4,memory_route.visit,Device.dwFrame);
        if (gameplay_route_arenas) {
            const struct mallinfo game=dlmallinfo();
            char arenas[330];
            sprintf_s(arenas,sizeof(arenas),"CORDON_ROUTE_ARENAS name=%s visit=%u waypoint=%u pda=%u frame=%u game_footprint=%u game_used=%u engine_footprint=%u engine_used=%u r1_footprint=%u r1_used=%u",
                name,memory_route.visit,memory_route.waypoint,memory_route.pda_visit,Device.dwFrame,
                u32(dlmalloc_footprint()),u32(game.uordblks),
                u32(xr_engine_dlmalloc_footprint()),u32(xr_engine_dlmalloc_used_bytes()),
                u32(xr_r1_dlmalloc_footprint()),u32(xr_r1_dlmalloc_used_bytes()));
            record("%s\n",arenas);
            enter();
            write_startup_line(arenas);
            leave();
        }
        if (!gameplay_motion_residency) return;
        const bool at_pda=!strcmp(name,"pda_before") && !memory_route.pda_visit;
        if (at_pda || !strcmp(name,"level_ready") || !strcmp(name,"pistol_after") || !strcmp(name,"resumed"))
            motion_residency_checkpoint(name);
        if (at_pda && gameplay_motion_reclaim) motion_reclaim_checkpoint();
        if (!strcmp(name,"resumed"))
            record("CORDON_PACKED_SAMPLE enabled=%u verify=%u decoded=%u\n",
                unsigned(xr_packed_motion_enabled),unsigned(xr_packed_motion_verify),unsigned(xr_packed_motion_read));
    }

    void memory_route_frame(CLevel& level,CActor& actor)
    {
        MemoryRouteProbe& probe=memory_route;
        const float heading=probe.waypoint==1?PI_DIV_2:.2f;
        if (!probe.age) {
            Fvector destination;
            if (probe.waypoint==0) destination.set(-208.864456f,-20.168003f,-143.759323f);
            else if (probe.waypoint==1) destination.set(-162.75f,-19.92f,-147.5f);
            else destination=probe.origin;
            teleport(actor,destination,heading);
            memory_route_point("route_arrive",&level,&actor);
        }
        if (probe.waypoint==1 && probe.age<120)
            actor.cam_Active()->Set(heading+2.f*PI*probe.age/120.f,0.f,0.f);
        LARGE_INTEGER clock;
        QueryPerformanceCounter(&clock);
        if(probe.age) probe.window[probe.age-1]=clock.QuadPart-probe.last_tick;
        probe.last_tick=clock.QuadPart;
        if (gameplay_route_frame_cost) {
            if (probe.age) memory_route_frame_cost.add(clock.QuadPart,frequency.QuadPart);
            else memory_route_frame_cost.begin(clock.QuadPart,frequency.QuadPart);
        }
        if (++probe.age<150) return;
        std::sort(probe.window,probe.window+_countof(probe.window));
        u64 total=0;
        for(u32 i=0;i<_countof(probe.window);++i) total+=probe.window[i];
        record("CORDON_MOTION_WINDOW visit=%u waypoint=%u frames=%u ticks=%I64u p95=%I64u max=%I64u hz=%I64u\n",
            probe.visit,probe.waypoint,unsigned(_countof(probe.window)),total,probe.window[141],probe.window[148],frequency.QuadPart);
        if (gameplay_route_frame_cost) memory_route_frame_cost.end(probe.visit,probe.waypoint,frequency.QuadPart);
        memory_route_point("route_settle",&level,&actor);
        probe.age=0;
        if (++probe.waypoint<3) return;
        probe.waypoint=0;
        if (++probe.visit<2) return;
        probe.traveling=false;
        open_saved_menu_pda(actor);
    }
