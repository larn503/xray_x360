    struct NpcStress {
        enum { Wave=25, Total=50, StableFrames=120 };
        unsigned phase, requested, ready_frames;
        u16 ids[Total];
        u32 nodes[Total];
        Fvector center;
        u64 started,phase_started,next_checkpoint;
        u32 free_start,free_min;
        NpcStress():phase(0),requested(0),ready_frames(0),started(0),phase_started(0),
            next_checkpoint(0),free_start(0),free_min(u32(-1)) {}
    } npc_stress;
    u32 stress_online[2],stress_live[2];

    bool stress_place(CLevel& level, CActor& actor, unsigned group)
    {
        NpcStress& s=npc_stress;
        static const char* sections[2]={"esc_stalker_respawn_1","esc_bandit_respawn_1"};
        game_sv_Single* single=dynamic_cast<game_sv_Single*>(level.Server->game);
        if (!single || !pSettings->section_exist(sections[group])) return false;
        const unsigned end=(group+1)*NpcStress::Wave;
        const CLevelGraph& graph=ai().level_graph();
        const GameGraph::_GRAPH_ID actor_graph=actor.ai_location().game_vertex_id();
        if (!ai().game_graph().valid_vertex_id(actor_graph)) return false;
        const u32 level_id=ai().game_graph().vertex(actor_graph)->level_id();
        Fvector down;
        down.set(0.f,-1.f,0.f);
        for (unsigned i=0; i<240 && s.requested<end; ++i) {
            Fvector p=s.center;
            const float east=9.f+float(i/16)*2.8f;
            p.x+=group?east:-east;
            p.z+=(int(i%16)-8)*3.0f;
            p.y+=14.f;
            collide::rq_result floor;
            if (!level.ObjectSpace.RayPick(p,down,32.f,collide::rqtStatic,floor,&actor)) continue;
            p.y-=floor.range;
            const u32 node=graph.vertex_id(p);
            if (!graph.valid_vertex_id(node)) continue;
            const Fvector snap=graph.vertex_position(node);
            if (snap.distance_to_sqr(p)>4.f) continue;
            const GameGraph::_GRAPH_ID area=ai().cross_table().vertex(node).game_vertex_id();
            if (!ai().game_graph().valid_vertex_id(area) || ai().game_graph().vertex(area)->level_id()!=level_id) continue;
            if (std::find(s.nodes,s.nodes+s.requested,node)!=s.nodes+s.requested) continue;
            CSE_Abstract* spawned=single->alife().spawn_item(sections[group],snap,node,area,ALife::_OBJECT_ID(-1));
            if (!spawned || spawned->ID==u16(-1)) return false;
            spawned->o_Angle.set(0.f,group?PI_DIV_2:-PI_DIV_2,0.f);
            s.ids[s.requested]=spawned->ID;
            s.nodes[s.requested]=node;
            ++s.requested;
            record("CORDON_NPC_SPAWN group=%u id=%u node=%u x=%.3f y=%.3f z=%.3f\n",
                group,spawned->ID,node,snap.x,snap.y,snap.z);
            if (s.requested%5==0) {
                MEMORYSTATUS memory={sizeof(memory)};
                GlobalMemoryStatus(&memory);
                s.free_min=_min(s.free_min,u32(memory.dwAvailPhys));
            }
        }
        return s.requested==end;
    }

    bool stress_collect(CLevel& level, u32 (&online)[2],u32 (&live)[2],u32 (&factions)[2])
    {
        NpcStress& s=npc_stress;
        CHARACTER_COMMUNITY community[2];
        community[0].set("stalker");
        community[1].set("bandit");
        for (unsigned i=0;i<s.requested;++i) {
            const unsigned group=i/NpcStress::Wave;
            const CSE_ALifeDynamicObject* server=ai().alife().objects().object(s.ids[i],true);
            if (!server || !server->m_bOnline) continue;
            CAI_Stalker* object=dynamic_cast<CAI_Stalker*>(level.Objects.net_Find(s.ids[i]));
            if (!object) continue;
            ++online[group];
            if (object->Community()!=community[group].index()) return false;
            ++factions[group];
            if (!object->g_Alive()) return false;
            ++live[group];
            // Retain live cohorts for the residency interval while AI updates continue.
            object->invulnerable(true);
        }
        return true;
    }

    void stress_memory(const char* label,CLevel& level,const u32 (&online)[2],const u32 (&live)[2])
    {
        NpcStress& s=npc_stress;
        MEMORYSTATUS memory={sizeof(memory)};
        GlobalMemoryStatus(&memory);
        if (s.phase<4) s.free_min=_min(s.free_min,u32(memory.dwAvailPhys));
        xr_native_core_stats core;
        xr_native_core_memory_snapshot(core);
        u32 textures=0,texture_count=0,lightmaps=0,lightmap_count=0;
        Device.Resources->_GetMemoryUsage(textures,texture_count,lightmaps,lightmap_count);
        record("CORDON_NPC_MEMORY point=%s frame=%u requested=%u stalkers=%u bandits=%u live_stalkers=%u live_bandits=%u client_objects=%u free=%u min_free=%u core=%I64u core_peak=%I64u lua=%I64u texture_bytes=%u lightmap_bytes=%u\n",
            label,Device.dwFrame,s.requested,online[0],online[1],live[0],live[1],level.Objects.o_count(),u32(memory.dwAvailPhys),
            s.free_min,core.live_bytes,core.peak_bytes,resource_lua_bytes(),textures,lightmaps);
        Msg("CORDON_NPC_CHECKPOINT point=%s requested=%u stalkers=%u bandits=%u free=%u min_free=%u",
            label,s.requested,online[0],online[1],u32(memory.dwAvailPhys),s.free_min);
    }

    void stress_frame(CLevel& level,CActor& actor,u64 now)
    {
        NpcStress& s=npc_stress;
        if (!s.started) {
            ZeroMemory(stress_online,sizeof(stress_online));
            ZeroMemory(stress_live,sizeof(stress_live));
            const Fvector& p=actor.Position();
            if (fabsf(p.x+208.864471f)>3.f || fabsf(p.z+143.759323f)>3.f) {
                gameplay_fail(&actor,"stress_save_position");
                return;
            }
            const auto& atp=cordonStops[1];
            s.center.set(atp.x,atp.y,atp.z);
            teleport(actor,s.center,atp.heading);
            s.started=s.phase_started=now;
            stage("cordon_npc_stress_placed",cycle);
            return;
        }
        const u64 hz=frequency.QuadPart;
        MEMORYSTATUS memory={sizeof(memory)};
        GlobalMemoryStatus(&memory);
        if (s.phase<4) s.free_min=_min(s.free_min,u32(memory.dwAvailPhys));
        if (now-s.phase_started>120*hz) {
            stress_memory("timeout",level,stress_online,stress_live);
            gameplay_fail(&actor,"stress_population_timeout");
            return;
        }
        if (s.phase==4) {
            for (unsigned i=0;i<s.requested;++i)
                if (level.Objects.net_Find(s.ids[i]) || ai().alife().objects().object(s.ids[i],true)) return;
            if (++s.ready_frames<120) return;
            const u32 none[2]={0,0};
            stress_memory("released_50",level,none,none);
            record("CORDON_NPC_STRESS_RELEASE removed=50 drained_frames=%u\n",s.ready_frames);
            stage("cordon_npc_stress_released",cycle);
            stop(&actor);
            return;
        }
        if (s.phase==0) {
            if (map_frame<121) return;
            s.free_start=memory.dwAvailPhys;
            s.free_min=s.free_start;
            xr_native_core_stats core;
            xr_native_core_memory_snapshot(core,true);
            stress_memory("baseline",level,stress_online,stress_live);
        }
        if (s.phase==0 || s.phase==2) {
            const unsigned group=s.phase/2;
            if (!stress_place(level,actor,group)) {
                stress_memory("spawn_incomplete",level,stress_online,stress_live);
                gameplay_fail(&actor,"stress_spawn_failed");
                return;
            }
            stress_memory(group?"server_50":"server_25",level,stress_online,stress_live);
            stage(group?"cordon_npc_server_50":"cordon_npc_server_25",cycle);
            ++s.phase;
            s.phase_started=now;
            s.ready_frames=0;
            return;
        }
        ZeroMemory(stress_online,sizeof(stress_online));
        ZeroMemory(stress_live,sizeof(stress_live));
        u32 factions[2]={0,0};
        if (!stress_collect(level,stress_online,stress_live,factions)) {
            stress_memory("population_mismatch",level,stress_online,stress_live);
            gameplay_fail(&actor,"stress_npc_dead_or_wrong_faction");
            return;
        }
        if (s.phase==3 && now>=s.next_checkpoint) {
            s.next_checkpoint=now+5*hz;
            stress_memory("admission",level,stress_online,stress_live);
        }
        const bool ready=stress_live[0]==NpcStress::Wave &&
            stress_live[1]==(s.phase==3?NpcStress::Wave:0);
        if (!ready) {s.ready_frames=0;return;}
        if (!s.ready_frames) {
            stress_memory(s.phase==1?"online_25":"online_50",level,stress_online,stress_live);
            stage(s.phase==1?"cordon_npc_online_25":"cordon_npc_online_50",cycle);
            gameplay.phase=s.phase;
            gameplay_begin(actor,now);
        } else if (!gameplay_sample(now)) {
            gameplay_fail(&actor,"stress_frame_sample");
            return;
        }
        if (s.phase==3)
            actor.cam_Active()->Set(cordonStops[1].heading+2.f*PI*float(s.ready_frames)/NpcStress::StableFrames,0.f,0.f);
        if (++s.ready_frames<=NpcStress::StableFrames) return;
        gameplay_report(actor);
        if (s.phase==1) {
            stress_memory("steady_25",level,stress_online,stress_live);
            s.phase=2;
            s.phase_started=now;
            return;
        }
        stress_memory("steady_50",level,stress_online,stress_live);
        record("CORDON_NPC_STRESS_COMPLETE stalkers=%u bandits=%u live=50 frames=%u baseline_free=%u min_free=%u used_peak=%u\n",
            stress_live[0],stress_live[1],NpcStress::StableFrames,s.free_start,s.free_min,s.free_start-_min(s.free_start,s.free_min));
        stage("cordon_npc_stress_complete",cycle);
        game_sv_Single* single=dynamic_cast<game_sv_Single*>(level.Server->game);
        if (!single) {
            gameplay_fail(&actor,"stress_release_server");
            return;
        }
        CALifeSimulator& simulator=single->alife();
        for (unsigned i=0;i<s.requested;++i) {
            const CSE_ALifeDynamicObject* object=ai().alife().objects().object(s.ids[i],true);
            if (object) CALifeSimulator__release(&simulator,const_cast<CSE_ALifeDynamicObject*>(object),true);
        }
        s.phase=4;
        s.phase_started=now;
        s.ready_frames=0;
    }


