// Included in the saved-menu experiment only. Compare the same frame schedule with UI off/on.
    struct UiResidencyProbe {
        bool running, exercise;
        u32 step, since;
        Fvector origin;
        UiResidencyProbe():running(false),exercise(false),step(0),since(0) {}
    } ui_residency;

    void residency_point(CLevel& level, CActor& actor, const char* name)
    {
        record("RESOURCE_WINDOW_POINT frame=%u point=%s texture_acquire_ticks=%I64u\n",
            Device.dwFrame,name,InterlockedCompareExchange64(&weather_acquire_ticks,0,0));
        DWORD latency=0,glitches=0,voices=0,rate=0;
        const bool available=xr_sound_performance(&latency,&glitches,&voices,&rate);
        record("PCM_OUTPUT frame=%u point=%s valid=%u latency_samples=%u glitches=%u voices=%u hz=%u\n",
            Device.dwFrame,name,unsigned(available),latency,glitches,voices,rate);
        MEMORYSTATUS mem={sizeof(mem)};
        GlobalMemoryStatus(&mem);
        xr_native_core_stats core;
        xr_native_core_memory_snapshot(core);
        u32 tex=0, nt=0, lm=0, nlm=0, cells[6];
        Device.Resources->_GetMemoryUsage(tex,nt,lm,nlm);
        xr_cell_read_stats(cells);
        const struct mallinfo game=dlmallinfo();
        const Fvector& p=actor.Position();
        record("RESIDENCY step=%u point=%s exercise=%u frame=%u free=%u textures=%u tex_n=%u lightmaps=%u core=%I64u blocks=%I64u lua=%I64u game_heap=%u game_used=%u r1_heap=%u r1_used=%u clients=%u cell_update=%u x=%.2f z=%.2f\n",
            ui_residency.step,name,unsigned(ui_residency.exercise),Device.dwFrame,
            u32(mem.dwAvailPhys),tex,nt,lm,core.live_bytes,core.live_blocks,resource_lua_bytes(),
            u32(dlmalloc_footprint()),u32(game.uordblks),u32(xr_r1_dlmalloc_footprint()),
            u32(xr_r1_dlmalloc_used_bytes()),level.Objects.o_count(),cells[0],p.x,p.z);
        if (!ui_residency.step)
            record("VM_CALIBRATION ok=%u\n",unsigned(heap_regions::calibration()));
        char vm[320];
        heap_regions::format(level,heap_regions::automatic,vm);
        char cp[320]; core_pages::format(cp);
        record("VM_POINT frame=%u step=%u %s %s\n",Device.dwFrame,ui_residency.step,vm,cp);
        char owners[560];
        sdk_memory::format(owners);
        record("SDK_POINT step=%u frame=%u %s\n",ui_residency.step,Device.dwFrame,owners);
        sdk_memory::write_sites(Device.dwFrame,name);
        spawn_resources::Frame resources;
        take_spawn_resources(resources);
        print_spawn_resources(resources,5,ui_residency.step,Device.dwFrame);
        const unsigned step=ui_residency.step;
        if (strcmp(name,"route_anchor")==0 && (step==1 || step==4 || step==18 || step>=29)) {
            if (!xr_cordon_core_sites(step,Device.dwFrame)) { gameplay_fail(&actor,"core_sites_balance"); return; }
            Msg("RESIDENCY_TEXTURES_BEGIN step=%u",step);
            Device.Resources->_DumpMemoryUsage();
            Msg("RESIDENCY_TEXTURES_END step=%u",step);
        }
    }

bool navigation_probe()
{
    const CLevelGraph& graph=ai().level_graph();
    CGraphEngine& engine=ai().graph_engine();
    const u32 count=graph.header().vertex_count();
    if (!count) return false;
    u32 seed=17, success=0, failed=0, visited=0, path_nodes=0, hash=2166136261u;
    LARGE_INTEGER hz, before, after;
    QueryPerformanceFrequency(&hz);
    u64 ticks=0;
    xr_vector<u32> path;
    for (u32 test=0; test<512; ++test) {
        seed=1664525u*seed+1013904223u;
        const u32 start=seed%count;
        u32 goal=start;
        for (u32 hop=0; hop<64+test%192; ++hop) {
            seed=1664525u*seed+1013904223u;
            const u32 next=graph.vertex(goal)->link((seed>>16)&3);
            if (graph.valid_vertex_id(next)) goal=next;
        }
        const bool limited=test%11==0;
        if (limited) goal=(goal+count/2)%count;
        GraphEngineSpace::CBaseParameters parameters(10000.f,limited ? 24 : 4096,8192);
        path.clear();
        QueryPerformanceCounter(&before);
        const bool found=engine.search(graph,start,goal,&path,parameters);
        QueryPerformanceCounter(&after);
        ticks+=after.QuadPart-before.QuadPart;
        const u32 explored=engine.m_algorithm->data_storage().get_visited_node_count();
        visited+=explored;
        hash=(hash^explored)*16777619u;
        hash=(hash^u32(found))*16777619u;
        if (!found) { ++failed; continue; }
        ++success;
        if (path.empty() || path.front()!=start || path.back()!=goal) return false;
        for (u32 i=0; i<path.size(); ++i) {
            if (!graph.valid_vertex_id(path[i])) return false;
            if (i) {
                unsigned dir=0;
                for (;dir<4 && graph.vertex(path[i-1])->link(dir)!=path[i];++dir) {}
                if (dir==4) return false;
            }
            hash=(hash^path[i])*16777619u;
        }
        path_nodes+=path.size();
    }
    record("NAV_QUERY requests=512 success=%u failed=%u visited=%u path_nodes=%u hash=%08x ticks=%I64u hz=%I64u\n",
           success,failed,visited,path_nodes,hash,ticks,u64(hz.QuadPart));
    return success && failed;
}

struct CacheQueryResults {
    u32 count,hash,nonempty;
    CacheQueryResults():count(0),hash(2166136261u),nonempty(0) {}
    void mix(u32 word) { hash=(hash^word)*16777619u; }
    void add(CDB::COLLIDER& collider,bool ray) {
        const u32 n=collider.r_count();mix(n);count+=n;if(n)++nonempty;
        if(!n)return;
        CDB::RESULT* rows=collider.r_begin();
        for(u32 j=0;j<n;++j) {
            mix(rows[j].id);mix(rows[j].dummy);
            if(ray) {u32 b[3];memcpy(b,&rows[j].range,sizeof(b));mix(b[0]);mix(b[1]);mix(b[2]);}
        }
    }
};
bool cache_query_probe(CLevel& level) {
    CDB::MODEL* model=level.ObjectSpace.GetStaticModel();
    if(!model || model->get_tris_count()<2)return false;
    model->syncronize();
    CDB::COLLIDER collider;CacheQueryResults results[9];u32 seed=17;
    LARGE_INTEGER begin,end,hz;
    QueryPerformanceFrequency(&hz);u64 ticks[9]={};
    const u32 ray_modes[3]={0,CDB::OPT_ONLYNEAREST,CDB::OPT_ONLYFIRST};
    for(u32 i=0;i<512;++i) {
        seed=1664525u*seed+1013904223u;
        const CDB::TRI& t=model->get_tris()[seed%model->get_tris_count()];
        Fvector center=model->get_verts()[t.verts[0]];
        center.add(model->get_verts()[t.verts[1]]);center.add(model->get_verts()[t.verts[2]]);center.mul(1.f/3);
        Fvector direction;direction.set(.03125f,-1,.015625f);direction.normalize();
        Fvector eye;eye.mad(center,direction,-4.f);
        for(unsigned m=0;m<3;++m) {
            collider.ray_options(ray_modes[m]);QueryPerformanceCounter(&begin);collider.ray_query(model,eye,direction,11.f);QueryPerformanceCounter(&end);ticks[m]+=end.QuadPart-begin.QuadPart;results[m].add(collider,true);
        }
        collider.ray_options(CDB::OPT_CULL|CDB::OPT_ONLYNEAREST|(1u<<4));
        QueryPerformanceCounter(&begin);collider.ray_query(model,eye,direction,11.f);QueryPerformanceCounter(&end);ticks[7]+=end.QuadPart-begin.QuadPart;results[7].add(collider,true);
        Fvector down;down.set(0.f,-1.f,0.f);
        Fvector top=center;top.y+=4.f;
        collider.ray_options(CDB::OPT_ONLYNEAREST);
        QueryPerformanceCounter(&begin);collider.ray_query(model,top,down,11.f);QueryPerformanceCounter(&end);
        ticks[8]+=end.QuadPart-begin.QuadPart;results[8].add(collider,true);
        Fvector half;half.set(1.25f,1.5f,1.75f);
        Fplane planes[6];
        for(unsigned axis=0;axis<3;++axis) for(unsigned side=0;side<2;++side) {
            Fplane& plane=planes[axis*2+side];plane.n.set(0,0,0);
            plane.n[axis]=side?1.f:-1.f;
            plane.d=-plane.n[axis]*center[axis]-half[axis];
        }
        CFrustum frustum;frustum.CreateFromPlanes(planes,6);
        for(unsigned m=0;m<2;++m) {
            const u32 mode=m?CDB::OPT_FULL_TEST:0;
            collider.box_options(mode);QueryPerformanceCounter(&begin);collider.box_query(model,center,half);QueryPerformanceCounter(&end);ticks[3+m]+=end.QuadPart-begin.QuadPart;results[3+m].add(collider,false);
            collider.frustum_options(mode);QueryPerformanceCounter(&begin);collider.frustum_query(model,frustum);QueryPerformanceCounter(&end);ticks[5+m]+=end.QuadPart-begin.QuadPart;results[5+m].add(collider,false);
        }
    }
    for(unsigned m=0;m<9;++m) {
        record("CFORM_QUERY mode=%u queries=512 nonempty=%u hits=%u ordered_hash=%08x\n",m,results[m].nonempty,results[m].count,results[m].hash);
        record("CFORM_QUERY_TIME mode=%u ticks=%I64u hz=%I64u\n",m,ticks[m],u64(hz.QuadPart));
        if(!results[m].nonempty)return false;
    }
    return true;
}

    void residency_frame(CLevel& level,CActor& actor)
    {
        UiResidencyProbe& s=ui_residency;
        static bool returning=false;
        static unsigned begin_frame=0, cursor=0;
        if (returning) {
            struct Waypoint { unsigned age; float x,y,z; unsigned sample; };
            static const Waypoint path[]={
#include "pcm-return-points.inc"
            };
            static LARGE_INTEGER prev, hz;
            static unsigned times[1025], intervals, over100;
            static __int64 sum;
            LARGE_INTEGER now;
            QueryPerformanceCounter(&now);
            if (prev.QuadPart) {
                const __int64 delta=now.QuadPart-prev.QuadPart;
                const unsigned ms=unsigned(delta*1000/hz.QuadPart);
                ++times[ms<1024 ? ms : 1024]; ++intervals; sum+=delta;
                if (delta*10>hz.QuadPart) ++over100;
            } else QueryPerformanceFrequency(&hz);
            prev=now;
            const unsigned age=Device.dwFrame-begin_frame;
            static unsigned ui_start=0, action=0;
            if (ui_start && action<4 && age-ui_start>=action*60) {
                CUIGameSP* ui=single_game_ui();
                if (!ui || !ui->PdaMenu || !ui->InventoryMenu) { gameplay_fail(&actor,"return_missing_ui"); return; }
                if (action==0 || action==2) ui->IR_OnKeyboardPress(action==0 ? DIK_M : DIK_I);
                else if (action==1 && ui->PdaMenu->IsShown()) g_hud->GetUI()->StartStopMenu(ui->PdaMenu,true);
                else if (action==3 && ui->InventoryMenu->IsShown()) g_hud->GetUI()->StartStopMenu(ui->InventoryMenu,true);
                else { gameplay_fail(&actor,"return_dialog_state"); return; }
                ++action;
            }
            if (cursor<_countof(path) && age>=path[cursor].age) {
                const Waypoint& pt=path[cursor++];
                Fvector pos; pos.set(pt.x,pt.y,pt.z);
                const CLevelGraph& graph=ai().level_graph();
                const u32 node=graph.vertex(actor.ai_location().level_vertex_id(),pos);
                if (graph.valid_vertex_id(node) && graph.inside(node,pos)) {
                    const float floor=graph.vertex_plane_y(node,pos.x,pos.z);
                    if (fabsf(floor-pt.y)<12.f) pos.y=floor+.1f;
                }
                const Fvector old=actor.Position();
                const float dx=pt.x-old.x, dz=pt.z-old.z;
                const float heading=(dx*dx+dz*dz>1.f) ? -atan2f(dx,dz) : actor.cam_Active()->yaw;
                teleport(actor,pos,heading);
                if (pt.sample) {
                    pda_pages::step=pt.sample;
                    s.step=pt.sample;
                    if (pt.sample==3) ui_start=age;
                    pda_pages::take("route_anchor","return");
                    if (!pda_pages::flush()) { gameplay_fail(&actor,"return_page_log"); return; }
                    residency_point(level,actor,"route_anchor");
                }
            }
            if (cursor==_countof(path) && age>=path[cursor-1].age+120) {
                if (action!=4) { gameplay_fail(&actor,"return_missing_actions"); return; }
                pda_pages::take("route_end","return");
                if (!pda_pages::flush()) { gameplay_fail(&actor,"return_page_log"); return; }
                if(!frame_pressure::finish()) { gameplay_fail(&actor,"pressure_trace_io"); return; }
                xr_report_particle_fog();
                record("PCM_RETURN_COMPLETE points=%u frames=%u\n",cursor,age);
                unsigned p50=0,p95=0,p99=0,n=0;
                for (unsigned ms=0;ms<=1024;++ms) {
                    if (n*100<intervals*50) p50=ms;
                    if (n*100<intervals*95) p95=ms;
                    if (n*100<intervals*99) p99=ms;
                    n+=times[ms];
                }
                Msg("CORDON_PFX_PACE frames=%u ticks=%I64d hz=%I64d p50=%u p95=%u p99=%u over100=%u",intervals,sum,hz.QuadPart,p50,p95,p99,over100);
                returning=false;
                s.running=false;
                open_saved_menu_pda(actor);
            }
            return;
        }
        static bool awaiting_tick=false;
        static LARGE_INTEGER action_begin;
        if(awaiting_tick && action_begin.QuadPart) {
            LARGE_INTEGER now,hz;QueryPerformanceCounter(&now);QueryPerformanceFrequency(&hz);
            record("UI_ACTION_STEP index=%u frame=%u us=%I64u\n",s.step-1,Device.dwFrame,
                (now.QuadPart-action_begin.QuadPart)*1000000/hz.QuadPart);
            action_begin.QuadPart=0;
        }
        // Capture the presented dialog after its opening sample, outside the measured interval.
        if(s.exercise && (s.step==1 || s.step==3 || s.step==9 || s.step==11) && Device.dwFrame-s.since==5) {
            if(!capture(900+s.step)){gameplay_fail(&actor,"ui_evidence_capture");return;}
        }
        if (awaiting_tick) {
            pda_pages::take("next_tick","-");
            awaiting_tick=false;
        }
        if (Device.dwFrame-s.since < 60u) return;
        pda_pages::take("settled","-");
        if (!pda_pages::flush()) { gameplay_fail(&actor,"page_log_write"); return; }
        pda_pages::step=s.step;
        if (!s.step && !pda_pages::calibrate()) { gameplay_fail(&actor,"page_calibration"); return; }
        s.since=Device.dwFrame;
        CUIGameSP* ui=single_game_ui();
        if (!ui || !ui->PdaMenu || !ui->InventoryMenu) {
            gameplay_fail(&actor,"residency_missing_ui");
            return;
        }
        bool pda=ui->PdaMenu->IsShown(), inv=ui->InventoryMenu->IsShown();
        const bool want_pda=s.exercise && s.step<12 && s.step%4==1;
        const bool want_inv=s.exercise && s.step<12 && s.step%4==3;
        if (pda!=want_pda || inv!=want_inv) {
            gameplay_fail(&actor,"residency_dialog_state");
            return;
        }
        if (s.step<12) {
            const char* points[]={"closed_before_map","map_visible","closed_after_map","inventory_visible"};
            residency_point(level,actor,points[s.step%4]);
            pda_pages::detail=true;
            pda_pages::take("before_action",points[s.step%4]);
            if (s.exercise) {
                QueryPerformanceCounter(&action_begin);
                if (pda) g_hud->GetUI()->StartStopMenu(ui->PdaMenu,true);
                else if (inv) g_hud->GetUI()->StartStopMenu(ui->InventoryMenu,true);
                else ui->IR_OnKeyboardPress(s.step%4==0 ? DIK_M : DIK_I);
            }
            pda_pages::take("after_action",points[s.step%4]);
            awaiting_tick=true;
        } else {
            pda_pages::detail=false;
            {
                if(!navigation_probe()){gameplay_fail(&actor,"navigation_probe");return;}
                if(!cache_query_probe(level)){gameplay_fail(&actor,"cform_query_probe");return;}
                record("UI_FOCUS_COMPLETE actions=%u\n",s.step);
                if(GetFileAttributesA("game:\\resource_player_long_probe.flag")==DWORD(-1)){s.running=false;open_saved_menu_pda(actor);return;}
            }
            returning=true;
            begin_frame=Device.dwFrame;
            pda_pages::step=1;
            s.step=1;
            pda_pages::take("route_anchor","return");
            if (!pda_pages::flush()) { gameplay_fail(&actor,"return_page_log"); return; }
            residency_point(level,actor,"route_anchor");
            return;
        }
        ++s.step;
    }
