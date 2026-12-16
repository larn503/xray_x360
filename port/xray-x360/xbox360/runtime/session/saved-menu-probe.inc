    struct SavedMenuProbe {
        u32 menu_frame, pda_frame, opened_frame, closed_frame;
        bool queued, save_queued, saw_level;
        SavedMenuProbe():menu_frame(0),pda_frame(0),opened_frame(0),closed_frame(0),queued(false),save_queued(false),saw_level(false) {}
    } saved_menu;

    void saved_menu_start(u32 frame)
    {
        if (saved_menu.queued || !saved_menu.menu_frame || frame-saved_menu.menu_frame<120) return;
        if (!MainMenu()->IsActive() || Engine.Event.Peek("KERNEL:start")) {
            gameplay_fail(NULL,"saved_menu_was_not_idle");
            return;
        }
        record("CORDON_SAVED_MENU_IDLE frames=%u level=0 queued=0\n",frame-saved_menu.menu_frame);
        if (gameplay_menu_idle_probe) {
            saved_menu.queued=true;
            stage("cordon_manual_menu_exit_requested",cycle);
            Console->Execute("quit");
            return;
        }
        Console->Execute("main_menu off");
        memory_route_point("menu_idle",NULL,NULL);
        Console->Execute("start server(pcm_combat_input/single/alife/load) client(localhost)");
        saved_menu.queued=!!Engine.Event.Peek("KERNEL:start");
        if (!saved_menu.queued) gameplay_fail(NULL,"saved_menu_load_not_queued");
    }

    void saved_menu_while_paused(CLevel& level,CActor& actor)
    {
        if (saved_menu.closed_frame) {
            if (Device.dwFrame-saved_menu.closed_frame<30) return;
            memory_route_point("resumed",&level,&actor);
            record("CORDON_SAVED_MENU_COMPLETE save=1 pages=1 pause=1 resume=1\n");
            stage("cordon_saved_menu_complete",cycle);
            stop(&actor);
            return;
        }
        if (Device.dwFrame-saved_menu.opened_frame<30) return;
        float lateral=0.f,forward=0.f;
        unsigned crouch=0;
        bool sprint=false;
        if (!MainMenu()->IsActive() || xr_gamepad_movement_xbox(&level,lateral,forward,crouch,sprint)) {
            gameplay_fail(&actor,"saved_menu_did_not_capture");
            return;
        }
        if (!saved_menu.save_queued) {
            memory_route_point("pause_visible",&level,&actor);
            Console->Execute(gameplay_memory_probe?"save cordon_memory_profile_check":"save resource_player_roundtrip");
            saved_menu.save_queued=true;
            return;
        }
        string_path path;
        if (!FS.exist(path,"$game_saves$",gameplay_memory_probe?"cordon_memory_profile_check":"resource_player_roundtrip",".sav")) {
            if (Device.dwFrame-saved_menu.opened_frame>480) gameplay_fail(&actor,"saved_menu_save_missing");
            return;
        }
        memory_route_point("save_published",&level,&actor);
        MainMenu()->Activate(false);
        if (MainMenu()->IsActive()) return;
        saved_menu.closed_frame=Device.dwFrame;
        record("CORDON_SAVED_MENU_CLOSED saved=1 active=0\n");
    }
