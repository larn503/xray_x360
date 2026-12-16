    struct GameplayRoute {
        enum { Still, RoadOut, RoadBack, Soldier, Dog, Complete, Capacity = 4096 };
        u32 phase, frames, minimum, xcel_reads;
        u64 start, previous, total, settle_since, online_since;
        u64 samples[Capacity];
        Fvector origin;
        u16 id;
        bool placed, selected, stimulated;

        GameplayRoute() : phase(Still), frames(0), start(0), previous(0), settle_since(0), online_since(0), id(u16(-1)),
            placed(false), selected(false), stimulated(false) {}
    } gameplay;

    void gameplay_fail(CActor* actor, const char* reason)
    {
        record("CORDON_GAMEPLAY_FAIL phase=%u reason=%s frames=%u\n",gameplay.phase,reason,gameplay.frames);
        valid_frames = false;
        stop(actor);
    }

    void gameplay_begin(CActor& actor, u64 now)
    {
        GameplayRoute& g = gameplay;
        g.start = g.previous = now;
        g.frames = 0;
        g.total = 0;
        g.minimum = u32(-1);
        g.origin = actor.Position();
        u32 cells[6];
        xr_cell_read_stats(cells);
        g.xcel_reads = cells[1];
    }

    bool gameplay_sample(u64 now)
    {
        GameplayRoute& g = gameplay;
        if (g.frames == GameplayRoute::Capacity || now <= g.previous)
            return false;
        const u64 elapsed = now - g.previous;
        g.samples[g.frames++] = elapsed;
        g.total += elapsed;
        g.previous = now;
        MEMORYSTATUS memory = {sizeof(memory)};
        GlobalMemoryStatus(&memory);
        g.minimum = _min(g.minimum,u32(memory.dwAvailPhys));
        return true;
    }

    void gameplay_report(CActor& actor)
    {
        GameplayRoute& g = gameplay;
        u32 cells[6];
        xr_cell_read_stats(cells);
        unsigned over100 = 0;
        for (u32 frame=0; frame<g.frames; ++frame)
            over100 += g.samples[frame]*10 > u64(frequency.QuadPart);
        std::sort(g.samples,g.samples+g.frames);
        const Fvector& p = actor.Position();
        const double ms = 1000.0/double(frequency.QuadPart);
        const double mean = ms*double(g.total)/g.frames;
        record("CORDON_GAMEPLAY_WINDOW phase=%u frames=%u fps=%.3f p95_ms=%.3f max_ms=%.3f over100=%u min_free=%u xcel_reads=%u start_x=%.3f start_z=%.3f end_x=%.3f end_z=%.3f\n",
            g.phase,g.frames,1000.0/mean,ms*g.samples[(g.frames*95+99)/100-1],ms*g.samples[g.frames-1],
            over100,g.minimum,cells[1]-g.xcel_reads,g.origin.x,g.origin.z,p.x,p.z);
    }

    bool gameplay_spawn(CLevel& level, CActor& actor)
    {
        GameplayRoute& g = gameplay;
        const bool dog = g.phase == GameplayRoute::Dog;
        const char* section = dog ? "dog_weak" : "esc_soldier_respawn_1";
        Fvector position = actor.Position();
        position.z -= dog ? 6.f : 9.f;
        Fvector down;
        down.set(0.f,-1.f,0.f);
        position.y += 3.f;
        collide::rq_result floor;
        if (!level.ObjectSpace.RayPick(position,down,7.f,collide::rqtStatic,floor,&actor) ||
            !pSettings->section_exist(section))
            return false;
        position.y -= floor.range-.08f;
        const u32 node = ai().level_graph().vertex_id(position);
        if (!ai().level_graph().valid_vertex_id(node))
            return false;
        const GameGraph::_GRAPH_ID graph = ai().cross_table().vertex(node).game_vertex_id();
        if (!ai().game_graph().valid_vertex_id(graph) || ai().game_graph().vertex(graph)->level_id() !=
            ai().game_graph().vertex(actor.ai_location().game_vertex_id())->level_id())
            return false;
        game_sv_Single* single = dynamic_cast<game_sv_Single*>(level.Server->game);
        if (!single) return false;
        CSE_Abstract* spawned = single->alife().spawn_item(section,position,node,graph,ALife::_OBJECT_ID(-1));
        if (!spawned || spawned->ID == u16(-1))
            return false;
        // Face the actor before the registered offline object switches online.
        spawned->o_Angle.set(0.f,0.f,0.f);
        g.id = spawned->ID;
        record("CORDON_GAMEPLAY_SPAWN phase=%u section=%s id=%u actor=%u node=%u graph=%u x=%.3f y=%.3f z=%.3f\n",
            g.phase,section,g.id,actor.ID(),node,unsigned(graph),position.x,position.y,position.z);
        return true;
    }

    static void gameplay_stimulus(CCustomMonster& target, CActor& actor)
    {
        // Deliver the same hit event exposed to the original mission scripts.
        CScriptHit hit;
        hit.m_fPower = .02f;
        hit.m_fImpulse = 0.f;
        hit.m_tHitType = ALife::eHitTypeFireWound;
        hit.m_tpDraftsman = actor.lua_game_object();
        hit.m_tDirection.sub(target.Position(),actor.Position());
        hit.m_tDirection.normalize_safe();
        target.lua_game_object()->Hit(&hit);
    }

#include "manual-memory-history.inc"
    void gameplay_manual_sample(CLevel& level, CActor& actor, u64 now)
    {
        MEMORYSTATUS memory = {sizeof(memory)};
        GlobalMemoryStatus(&memory);
        minimum_available = play_samples ? _min(minimum_available,u32(memory.dwAvailPhys)) : memory.dwAvailPhys;
        manual_memory_history(level,actor,now,memory.dwAvailPhys);
        ++play_samples;
        if (previous_tick && now > u64(previous_tick)) {
            const LONGLONG elapsed = now-previous_tick;
            ++interval_count;
            interval_ticks += elapsed;
            longest_interval = _max(longest_interval,elapsed);
            over100 += elapsed*10 > frequency.QuadPart;
        }
        previous_tick = now;
    }

    void gameplay_manual_report()
    {
        if (!interval_count || !interval_ticks) return;
        const double milliseconds = 1000.0/double(frequency.QuadPart);
        record("CORDON_GAMEPLAY_MANUAL frames=%u fps=%.3f max_ms=%.3f over100=%u min_free=%u\n",
            interval_count,double(frequency.QuadPart)*interval_count/interval_ticks,
            milliseconds*longest_interval,over100,minimum_available);
    }

    #include "saved-menu-probe.inc"
    #include "../memory/memory-route-probe.inc"

    u32 pistol_probe_frame;
    u16 pistol_probe_id;
    bool pistol_probe_active;
    void gameplay_pistol_frame(CLevel& level,CActor& actor)
    {
        if (map_frame == 1) {
            pistol_probe_frame = 0;
            pistol_probe_active = false;
            Fvector point;
            point.set(-208.864456f,-20.168003f,-143.759323f);
            if (!gameplay_saved_menu_probe) teleport(actor,point,.2f);
            record("CORDON_PISTOL_PROBE location=village weapon=wpn_pb\n");
            return;
        }
        if (map_frame < 45) return;
        if (map_frame == 45) {
            memory_route_point("pistol_before",&level,&actor);
            PIItem equipped_slot=actor.inventory().ItemFromSlot(PISTOL_SLOT);
            if (gameplay_saved_menu_probe && equipped_slot && equipped_slot->object().cNameSect()=="wpn_pb") {
                pistol_probe_id=equipped_slot->object().ID();
                record("CORDON_PISTOL_RESTORED id=%u actor=%u\n",pistol_probe_id,actor.ID());
                return;
            }
            game_sv_Single* single = dynamic_cast<game_sv_Single*>(level.Server->game);
            if (!single) { gameplay_fail(&actor,"pistol_server"); return; }
            CSE_Abstract* item=CALifeSimulator__spawn_item2(&single->alife(),"wpn_pb",actor.Position(),
                actor.ai_location().level_vertex_id(),actor.ai_location().game_vertex_id(),actor.ID());
            if (!item) { gameplay_fail(&actor,"pistol_spawn"); return; }
            pistol_probe_id=item->ID;
            record("CORDON_PISTOL_GRANTED id=%u actor=%u\n",pistol_probe_id,actor.ID());
            return;
        }
        PIItem pistol=actor.inventory().ItemFromSlot(PISTOL_SLOT);
        if (!pistol || pistol->object().ID()!=pistol_probe_id) {
            if (map_frame > 300) gameplay_fail(&actor,"pistol_not_in_slot");
            return;
        }
        if (!pistol_probe_frame && actor.inventory().ActiveItem()!=pistol) {
            actor.IR_OnKeyboardPress(kWPN_2);
            actor.IR_OnKeyboardRelease(kWPN_2);
            pistol_probe_frame=map_frame;
            return;
        }
        if (!pistol_probe_frame) pistol_probe_frame=map_frame;
        if (actor.inventory().ActiveItem()==pistol && !pistol_probe_active) {
            pistol_probe_active=true;
            record("CORDON_PISTOL_ACTIVE id=%u frame=%u\n",pistol_probe_id,map_frame);
            stage("cordon_pistol_active",cycle);
        }
        if (map_frame-pistol_probe_frame < 180) return;
        if (!pistol_probe_active || actor.inventory().ActiveItem()!=pistol) {
            gameplay_fail(&actor,"pistol_not_active");
            return;
        }
        record("CORDON_PISTOL_COMPLETE id=%u elapsed_frames=%u\n",pistol_probe_id,map_frame-pistol_probe_frame);
        stage("cordon_pistol_probe_complete",cycle);
        if (gameplay_memory_probe) {
            memory_route_point("pistol_after",&level,&actor);
            memory_route.origin=actor.Position();
            memory_route.traveling=true;
            return;
        }
        if (gameplay_saved_menu_probe) {
            ui_residency.running=true;
            ui_residency.exercise=true;
            ui_residency.origin=actor.Position();
            ui_residency.since=Device.dwFrame;
            psActorFlags.set(AF_GODMODE,TRUE);
        }
        else stop(&actor);
    }

    void open_saved_menu_pda(CActor& actor)
    {
        CUIGameSP* ui=single_game_ui();
        memory_route_point("pda_before",static_cast<CLevel*>(g_pGameLevel),&actor);
        stage("cordon_saved_menu_pda_begin",cycle);
        if (!ui || !ui->PdaMenu || !ui->IR_OnKeyboardPress(DIK_M) || !ui->PdaMenu->IsShown()) {
            gameplay_fail(&actor,"saved_menu_pda_open_failed");
            return;
        }
        saved_menu.pda_frame=Device.dwFrame;
    }

    void saved_menu_pda_frame(CActor& actor)
    {
        if (Device.dwFrame-saved_menu.pda_frame<45) return;
        CLevel* level=static_cast<CLevel*>(g_pGameLevel);
        CUIGameSP* ui=single_game_ui();
        if (!ui || !ui->PdaMenu || !ui->PdaMenu->IsShown()) {
            gameplay_fail(&actor,"saved_menu_pda_not_visible");
            return;
        }
        memory_route_point("pda_visible",level,&actor);
        if (gameplay_memory_probe) g_hud->GetUI()->StartStopMenu(ui->PdaMenu,true);
        else ui->IR_OnKeyboardPress(DIK_M);
        if (ui->PdaMenu->IsShown()) {
            gameplay_fail(&actor,"saved_menu_pda_close_failed");
            return;
        }
        stage("cordon_saved_menu_pda_drawn",cycle);
        memory_route_point("pda_closed",level,&actor);
        if (gameplay_memory_probe && ++memory_route.pda_visit<2) {
            saved_menu.pda_frame=0;
            memory_route.pda_closed=Device.dwFrame;
            return;
        }
        memory_route_point("pause_before",level,&actor);
        Console->Execute("main_menu on");
        if (!MainMenu()->IsActive()) { gameplay_fail(&actor,"saved_menu_open_failed"); return; }
        saved_menu.opened_frame=Device.dwFrame;
    }

#include "ui-residency-probe.inc"
    struct MenuProbe {
        unsigned phase, frame;
        CUISequencer* hint;
        MenuProbe():phase(0),frame(0),hint(NULL) {}
    } menu_probe;

    void gameplay_menu_frame(CLevel& level,CActor& actor)
    {
        MenuProbe& m=menu_probe;
        if (m.phase==0) {
            if (map_frame<35) return;
            Fvector village;
            village.set(-208.864456f,-20.168003f,-143.759323f);
            teleport(actor,village,.2f);
            psActorFlags.set(AF_GODMODE,TRUE);
            m.hint=xr_new<CUISequencer>();
            m.hint->Start("part_3_jump");
            m.frame=Device.dwFrame;
            m.phase=1;
            return;
        }
        if (m.phase==1) {
            if (Device.dwFrame-m.frame<20) return;
            float lateral=0.f,forward=0.f;
            unsigned crouch=0;
            bool sprint=false;
            const bool forwards=m.hint->IsActive() && pInput->CurrentIR()==m.hint &&
                xr_gamepad_movement_xbox(&level,lateral,forward,crouch,sprint);
            m.hint->Destroy();
            xr_delete(m.hint);
            record("CORDON_MENU_PROBE_HINT focused=1 forwards=%u\n",unsigned(forwards));
            if (!forwards) { gameplay_fail(&actor,"passive_hint_ate_analog"); return; }
            Fvector point;
            point.set(cordonStops[1].x,cordonStops[1].y,cordonStops[1].z);
            teleport(actor,point,cordonStops[1].heading);
            m.frame=Device.dwFrame;
            m.phase=2;
            return;
        }
        if (m.phase==2) {
            if (Device.dwFrame-m.frame<75) return;
            const u32 reclaimed=xr_menu_cell_reclaim_xbox?xr_menu_cell_reclaim_xbox(u32(-1)):0;
            record("CORDON_MENU_PROBE_RECLAIM bytes=%u\n",reclaimed);
            if (!reclaimed) { gameplay_fail(&actor,"no_inactive_xcel"); return; }
            Console->Execute("main_menu");
            m.frame=Device.dwFrame;
            m.phase=3;
            return;
        }
        if (m.phase==3) {
            if (Device.dwFrame-m.frame<20) return;
            float lateral=0.f,forward=0.f;
            unsigned crouch=0;
            bool sprint=false;
            if (!MainMenu() || !MainMenu()->IsActive() ||
                xr_gamepad_movement_xbox(&level,lateral,forward,crouch,sprint)) {
                gameplay_fail(&actor,"pause_menu_state");
                return;
            }
            record("CORDON_MENU_PROBE_OPEN active=1 gameplay_focus=0\n");
            Console->Execute("save cordon_menu_check");
            m.frame=Device.dwFrame;
            m.phase=4;
            return;
        }
        if (m.phase==4) {
            if (Device.dwFrame-m.frame<30) return;
            string_path path;
            const bool saved=FS.exist(path,"$game_saves$","cordon_menu_check",".sav");
            if (!saved) {
                if (Device.dwFrame-m.frame>480) gameplay_fail(&actor,"save_file_missing");
                return;
            }
            MainMenu()->Activate(false);
            if (MainMenu()->IsActive()) return;
            record("CORDON_MENU_PROBE_SAVED active=0 file=1\n");
            m.phase=5;
            m.frame=Device.dwFrame;
            return;
        }
        if (Device.dwFrame-m.frame>=30) {
            record("CORDON_MENU_PROBE_COMPLETE hint=1 reclaim=1 menu=1 save=1 resume=1\n");
            stage("cordon_menu_probe_complete",cycle);
            stop(&actor);
        }
    }

#include "atp-profile.inc"
#include "../simulation/npc-stress.inc"

    void gameplay_frame(CLevel* level, CActor* actor, LARGE_INTEGER clock)
    {
        if(level && actor) frame_pressure::step(Device.dwFrame);
        if (ui_residency.running && level && actor) { residency_frame(*level,*actor); return; }
        if (gameplay_saved_menu_probe && saved_menu.opened_frame && level && actor) {
            saved_menu_while_paused(*level,*actor);
            return;
        }
        if (gameplay_memory_probe && memory_route.pda_closed && level && actor) {
            if (Device.dwFrame-memory_route.pda_closed>=45 && !Device.Paused()) {
                memory_route.pda_closed=0;
                open_saved_menu_pda(*actor);
            }
            return;
        }
        if (gameplay_saved_menu_probe && saved_menu.pda_frame && level && actor) {
            saved_menu_pda_frame(*actor);
            return;
        }
        if (gameplay_menu_probe && menu_probe.phase>=3 && level && actor) {
            gameplay_menu_frame(*level,*actor);
            return;
        }
        if (actor && !actor->g_Alive() && !gameplay_manual) {
            gameplay_fail(actor,"actor_died");
            return;
        }
        if (!valid_actor(level,actor) || Device.dwPrecacheFrame || !ai().get_alife() || Device.Paused()) {
            if (gameplay_manual) previous_tick = 0;
            return;
        }
        const bool ordinary_player = gameplay_manual && !gameplay_saved_menu_probe && !gameplay_menu_probe &&
            !gameplay_pistol_probe && !gameplay_atp_profile && !gameplay_npc_stress && !gameplay_memory_probe;
        if (!*level->name() || (!ordinary_player && xr_strcmp(*level->name(),"l01_escape"))) return;
        const u64 now = clock.QuadPart, hz = frequency.QuadPart;
        if (!running) {
            running = level_actor_ready = player_ready = true;
            first_counts = xr_session_observe_xbox::snapshot();
            play_samples = minimum_available = minimum_frame = interval_count = 0;
            previous_tick = interval_ticks = longest_interval = over100 = 0;
            record("CORDON_GAMEPLAY_READY manual=%u alife=1 god=%u\n",unsigned(gameplay_manual),unsigned(GodMode()));
            if (ordinary_player) record("CAMPAIGN_PLAYER_READY level=%s\n",*level->name());
            stage("cordon_gameplay_ready",cycle);
            memory_route_point("level_ready",level,actor);
        }
        ++completed;
        ++map_frame;
        player_frame = completed;
        if (gameplay_atp_auto || gameplay_npc_stress) {
            finished_visits = 1;
            if (gameplay_npc_stress) stress_frame(*level,*actor,now);
            else atp_profile(*level,*actor,now);
            return;
        }
        if (gameplay_manual) {
            finished_visits = 1;
            gameplay_manual_sample(*level,*actor,now);
            if (gameplay_memory_probe && memory_route.traveling) memory_route_frame(*level,*actor);
            else if (gameplay_saved_menu_probe) {
                if (map_frame >= 180) {
                    ui_residency.running=true;
                    ui_residency.exercise=true;
                    ui_residency.origin=actor->Position();
                    ui_residency.since=Device.dwFrame;
                    psActorFlags.set(AF_GODMODE,TRUE);
                    stage("cordon_pda_stationary_begin",cycle);
                }
            } else if (gameplay_pistol_probe) gameplay_pistol_frame(*level,*actor);
            if (gameplay_menu_probe) gameplay_menu_frame(*level,*actor);
            if (gameplay_atp_profile) atp_profile(*level,*actor,now);
            return;
        }
        if (!GodMode()) psActorFlags.set(AF_GODMODE,TRUE);
        if (!GodMode()) { gameplay_fail(actor,"actor_protection"); return; }

        GameplayRoute& g = gameplay;
        const float west = -201.5f, east = -162.75f, road_z = -147.5f;
        if (!g.placed) {
            Fvector position;
            float heading = 0.f;
            if (g.phase == GameplayRoute::Still) {
                position.set(-208.864456f,-20.168003f,-143.759323f);
                heading = .2f;
            } else if (g.phase == GameplayRoute::RoadOut) {
                position.set(west,-19.92f,road_z);
                heading = PI_DIV_2;
            } else if (g.phase == GameplayRoute::Soldier) {
                position.set(-69.3f,-4.2694f,-91.7f);
                heading = PI;
            } else if (g.phase == GameplayRoute::Dog) {
                position.set(70.7f,-10.2012f,257.6f);
                heading = PI;
            }
            if (g.phase != GameplayRoute::RoadBack)
                teleport(*actor,position,heading);
            g.placed = true;
            g.settle_since = now;
            return;
        }

        if (!g.start) {
            if (g.phase == GameplayRoute::Still && now-g.settle_since < 3*hz) return;
            gameplay_begin(*actor,now);
            if (g.phase >= GameplayRoute::Soldier && !gameplay_spawn(*level,*actor)) {
                gameplay_fail(actor,"spawn");
            }
            return;
        }
        if (!gameplay_sample(now)) { gameplay_fail(actor,"sample_limit_or_clock"); return; }

        const u64 elapsed = now - g.start;
        if (g.phase == GameplayRoute::Still) {
            if (elapsed < 15*hz) return;
        } else if (g.phase < GameplayRoute::Soldier) {
            const Fvector& p = actor->Position();
            const float target = g.phase == GameplayRoute::RoadOut ? east : west+.25f;
            const float remaining = g.phase == GameplayRoute::RoadOut ? target-p.x : p.x-target;
            const float lateral = _abs(p.z-road_z);
            if (elapsed > 35*hz || lateral > 3.f || p.y < -22.f || p.y > -18.f) {
                gameplay_fail(actor,"road_progress");
                return;
            }
            if (remaining > .5f || lateral > .7f) {
                const float limit = lateral > 1.f ? .45f : 2.f;
                actor->cam_Active()->Set(atan2f(_max(-limit,_min(limit,target-p.x)),road_z-p.z),0.f,0.f);
                if (!holding) {
                    actor->IR_OnKeyboardPress(kFWD);
                    holding = true;
                }
                actor->IR_OnKeyboardHold(kFWD);
                return;
            }
            actor->IR_OnKeyboardRelease(kFWD);
            holding = false;
            movement_seen = true;
        } else {
            const CSE_ALifeDynamicObject* server = ai().alife().objects().object(g.id,true);
            CCustomMonster* target = dynamic_cast<CCustomMonster*>(level->Objects.net_Find(g.id));
            if (server && server->m_bOnline && target && target->g_Alive()) {
                if (!g.online_since) {
                    g.online_since = now;
                    record("CORDON_GAMEPLAY_ONLINE phase=%u id=%u ms=%.3f\n",g.phase,g.id,1000.0*double(elapsed)/hz);
                }
                const CEntity* enemy = g.phase == GameplayRoute::Dog ?
                    target->GetCurrentEnemy() : target->memory().enemy().selected();
                if (!g.selected && enemy == actor) {
                    g.selected = true;
                    record("CORDON_GAMEPLAY_REACTION phase=%u id=%u enemy=%u actor=%u ms=%.3f distance=%.3f\n",
                        g.phase,g.id,enemy->ID(),actor->ID(),1000.0*double(elapsed)/hz,target->Position().distance_to(actor->Position()));
                }
                if (!g.selected && !g.stimulated && now-g.online_since >= 5*hz) {
                    gameplay_stimulus(*target,*actor);
                    g.stimulated = true;
                    record("CORDON_GAMEPLAY_STIMULUS phase=%u id=%u actor=%u ms=%.3f\n",
                        g.phase,g.id,actor->ID(),1000.0*double(elapsed)/hz);
                }
            }
            if (elapsed >= 45*hz && !g.selected) { gameplay_fail(actor,g.online_since?"no_actor_target":"no_online"); return; }
            if (elapsed < 15*hz || !g.selected) return;
        }
        if (g.frames < 15) { gameplay_fail(actor,"short_window"); return; }
        gameplay_report(*actor);
        g.start = g.online_since = 0;
        g.placed = g.selected = g.stimulated = false;
        if (++g.phase != GameplayRoute::Complete) return;
        finished_visits = 1;
        record("CORDON_GAMEPLAY_COMPLETE windows=5 movement=1 enemy=1 mutant=1\n");
        stop(actor);
    }
