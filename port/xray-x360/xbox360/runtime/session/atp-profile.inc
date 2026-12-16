    unsigned atp_phase, atp_age;
    Fvector atp_spawn;

    void atp_memory(CLevel& level, CActor& actor, const char* point)
    {
        MEMORYSTATUS memory={sizeof(memory)};
        GlobalMemoryStatus(&memory);
        u32 textures=0,texture_count=0,lightmaps=0,lightmap_count=0;
        Device.Resources->_GetMemoryUsage(textures,texture_count,lightmaps,lightmap_count);
        u32 monsters=0,humans=0,near_humans=0,near_monsters=0;
        const u32 objects=level.Objects.o_count();
        const Fvector& p=actor.Position();
        for (u32 i=0;i<objects;++i) {
            CObject* object=level.Objects.o_get_by_iterator(i);
            if (object==&actor) continue;
            CCustomMonster* monster=dynamic_cast<CCustomMonster*>(object);
            if (!monster || !monster->g_Alive()) continue;
            const bool nearby=p.distance_to_sqr(monster->Position())<=45.f*45.f;
            if (dynamic_cast<CAI_Stalker*>(monster)) {
                ++humans;
                near_humans+=nearby;
            } else {
                ++monsters;
                near_monsters+=nearby;
            }
        }
        xr_native_core_stats core;
        xr_native_core_memory_snapshot(core);
        record("CORDON_ATP_HEAPS point=%s frame=%u core=%I64u lua=%I64u\n",point,Device.dwFrame,core.live_bytes,resource_lua_bytes());
        record("CORDON_ATP_MEMORY point=%s frame=%u free=%u client_objects=%u humans=%u near_humans=%u monsters=%u near_monsters=%u texture_bytes=%u textures=%u lightmap_bytes=%u lightmaps=%u x=%.3f y=%.3f z=%.3f\n",
            point,Device.dwFrame,u32(memory.dwAvailPhys),objects,humans,near_humans,monsters,near_monsters,
            textures,texture_count,lightmaps,lightmap_count,p.x,p.y,p.z);
    }

    void atp_profile(CLevel& level, CActor& actor, u64 now)
    {
        const char* points[]={"save_village","atp_arrival","atp_turn","village_return","atp_return"};
        if (map_frame==1) {
            atp_phase=atp_age=0;
            atp_spawn=actor.Position();
            if (fabsf(atp_spawn.x+208.864471f)>3.f || fabsf(atp_spawn.z+143.759323f)>3.f) {
                gameplay_fail(&actor,"unexpected_save_position");
                return;
            }
            psActorFlags.set(AF_GODMODE,TRUE);
        }
        if (!atp_age) {
            gameplay.phase=atp_phase;
            gameplay_begin(actor,now);
            atp_memory(level,actor,points[atp_phase]);
            if (atp_phase==4 && fog_flag("game:\\cordon_atp_pressure_probe.flag")) {
                MEMORYSTATUS memory={sizeof(memory)};
                GlobalMemoryStatus(&memory);
                const u32 target=memory.dwAvailPhys+8u*1024*1024;
                xr_atp_test_inactive_reserve(target);
                record("CORDON_ATP_PRESSURE_FORCED current=%u target=%u\n",u32(memory.dwAvailPhys),target);
            }
        } else if (!gameplay_sample(now)) {
            gameplay_fail(&actor,"atp_time_sample");
            return;
        }
        if (atp_phase==2) actor.cam_Active()->Set(cordonStops[1].heading+2.f*PI*atp_age/120.f,0.f,0.f);
        if (++atp_age<121) return;
        gameplay_report(actor);
        if (atp_phase==1) motion_profile_active=false;
        atp_memory(level,actor,points[atp_phase]);
        if (atp_phase==4) {
            xr_atp_test_inactive_reserve(16u*1024*1024);
            const u32 reclaimed=xr_menu_cell_reclaim_xbox?xr_menu_cell_reclaim_xbox(u32(-1)):0;
            atp_memory(level,actor,"atp_after_inactive_reclaim");
            record("CORDON_ATP_COMPLETE save=1 atp=1 turn=1 return=1 reclaimed=%u\n",reclaimed);
            stage("cordon_atp_saved_profile_complete",cycle);
            stop(&actor);
            return;
        }
        ++atp_phase;
        atp_age=0;
        Fvector target;
        if (atp_phase==1 || atp_phase==4) {
            if (atp_phase==1) motion_profile_active=true;
            const auto& point=cordonStops[1];
            target.set(point.x,point.y,point.z);
            teleport(actor,target,point.heading);
        } else if (atp_phase==3) {
            teleport(actor,atp_spawn,.2f);
        }
    }

