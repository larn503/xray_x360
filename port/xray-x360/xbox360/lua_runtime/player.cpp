extern "C" bool xr_cordon_core_sites(unsigned long,unsigned long);
extern "C" void xr_report_particle_fog();
#define NO_ENGINE_API
extern "C" {
#include "../../xrLua/src/lualib.h"
unsigned xr_lua_table_fast = 0;
unsigned xr_sound_lookup_mode = 0;
unsigned xr_archive_audio_mode = 0;
unsigned xr_archive_dds_mode = 0;
unsigned xr_voice_variants_mode = 0;
unsigned xr_ogg_metadata_mode = 0;
unsigned xr_ogg_setup_mode = 0;
unsigned xr_archive_audio_thread = 0;
}
#include "../../xr_3da/xrGame/pch_script.h"
#include "../../xr_3da/x_ray.h"
#include "../../xr_3da/Engine.h"
#include "../../xr_3da/xr_ioconsole.h"
#include "../../xr_3da/xr_input.h"
#include "../../xr_3da/Render.h"
#include "../../xr_3da/IGame_Persistent.h"
#include "../../xr_3da/application_settings_xbox.h"
#include "../../xr_3da/native_modules_xbox.h"
#include "../../xr_3da/xrGame/ai_space.h"
#include "../../xr_3da/xrGame/script_engine.h"
#include "../../xr_3da/xrGame/object_factory.h"
#include "../../xrCore/xrMemory_native_stats.h"
#include "../../xr_3da/SkeletonMotions.h"
extern "C" {
LPCSTR xr_motion_residency_point=0;
bool xr_packed_motion_enabled=false, xr_packed_motion_verify=false, xr_packed_motion_measure=false;
volatile LONG xr_packed_motion_read=0;
}
#include "session_settings_values.h"
#define TRIVIAL_ENCRYPTOR_DECODER
#include "../../xr_3da/trivial_encryptor.h"
#include "../../xr_3da/xrGame/Level.h"
#include "../../xr_3da/xrGame/Actor.h"
#include "../../xr_3da/xrGame/CustomZone.h"
#include "../../xr_3da/xrGame/CustomMonster.h"
#include "../../xr_3da/xrGame/memory_manager.h"
#include "../../xr_3da/xrGame/enemy_manager.h"
#include "../../xr_3da/xrGame/xrServer.h"
#include "../../xr_3da/xrGame/game_sv_single.h"
#include "../../xr_3da/xrGame/inventory.h"
#include "../../xr_3da/xrGame/inventory_item.h"
#include "../../xr_3da/xrGame/script_game_object.h"
#include "../../xr_3da/xrGame/script_hit.h"
#include "../../xr_3da/xrGame/alife_simulator.h"
#include "../../xr_3da/xrGame/alife_time_manager.h"
#include "../../xr_3da/xrGame/alife_object_registry.h"
#include "../../xr_3da/xrGame/xrServer_Objects_ALife_Monsters.h"
#include "../../xr_3da/xrGame/Physics.h"
#include "../../xr_3da/xrGame/CharacterPhysicsSupport.h"
#include "../../xr_3da/xrGame/PHMovementControl.h"
#include "../../xr_3da/xrGame/game_level_cross_table.h"
#include "../../xr_3da/xrGame/level_graph.h"
#include "../../xr_3da/xrGame/game_graph.h"
#include "../../xr_3da/xrGame/graph_engine.h"
CSE_Abstract *CALifeSimulator__spawn_item2(CALifeSimulator*,LPCSTR,const Fvector&,u32,GameGraph::_GRAPH_ID,ALife::_OBJECT_ID);
void CALifeSimulator__release(CALifeSimulator*,CSE_Abstract*,bool);
#include "../../xr_3da/xrGame/ai_object_location.h"
#include "../../xr_3da/session_observe_xbox.h"
#include "../../xr_3da/xrGame/xr_level_controller.h"
#include "session_preview_front_bmp.h"
#include "../../xr_3da/xrGame/ui/UIGameTutorial.h"
#include "../../xr_3da/ResourceManager.h"
#include "../../xr_3da/xrGame/ai/stalker/ai_stalker.h"
#include "../../xr_3da/xr_gamepad_gameplay_xbox.h"
#include "../../xr_3da/xrRender_R1/menu_memory_xbox.h"
#include <stdarg.h>
#include "../runtime/session/frame_cpu_stats.h"
#include "../runtime/session/client-update-trace.h"
#include "../runtime/spatial/spatial_level_profile.h"
#include "../runtime/audio/sound_lookup_trace.h"
#include "../runtime/session/asset_spawn_detail.h"
extern "C" void xr_archive_dds_detail(asset_spawn_detail::Read* out);
#include "../runtime/simulation/spawn_phases.h"
#include "../runtime/audio/voice_variant_trace.h"
#include "../runtime/audio/ogg_metadata.h"
#include "../runtime/session/scheduler_detail.h"
#include "../runtime/session/scheduler-frame-budget.h"
#include "../runtime/spatial/particle_cost.h"
#include "../runtime/session/stalker_cost.h"
#include "../runtime/simulation/npc_base_cost.h"
#include "../runtime/simulation/smart_zone_profile.h"
#include "../runtime/session/scheduler_dwell.h"
#include "../runtime/session/route-update-timing.h"
extern "C" { bool xr_cordon_update_timing=false; }
#include "../runtime/simulation/smart_zone_phases.h"
#include "../runtime/simulation/smart_zone_inner.h"
#include "../runtime/simulation/ini_session_metrics.h"
#include "../runtime/session/restriction_timing.h"
namespace npc_base_cost { bool enabled=false; u32 depth=0; particle_cost::Cost costs[Count]; }
#include "../runtime/simulation/lua_detail.inc"
#include "../runtime/simulation/goap_trace.h"
namespace npc_state_goap {
unsigned depth, evaluating, calls;
Phase current;
Update sample, total, longest;
bool marked_script_call()
{
    return npc_base_cost::depth==1 && npc_lua_detail::installed && npc_lua_detail::active==npc_lua_detail::State;
}
}
namespace npc_state_gc {
npc_state_goap::Timing window[npc_state_goap::CollectorKinds];
unsigned buckets;
}
namespace level_gc_profile { bool active_on_thread(); }
extern "C" { unsigned xr_cordon_batch_sweep=0; }
extern "C" void xr_cordon_sweep_buckets(unsigned count)
{
    if (xr_smart_zone_inner_gc_context()) xr_smart_zone_inner_gc_buckets(count);
    else if (!level_gc_profile::active_on_thread()) npc_state_gc::buckets+=count;
}
#include "../runtime/session/sweep_fixture.inc"
#include "../runtime/simulation/level-gc-slice.h"
#include "../runtime/session/userdata-spans.h"
#include "../runtime/render/cell-visual-lookup.h"
#include "../runtime/render/cell-shader-pair.h"
#include "../runtime/session/userdata-spans-fixture.inc"
#include "../runtime/simulation/level-gc-slice-fixture.inc"
#include "../runtime/simulation/level-gc-profile.inc"
extern int psLUA_GCSTEP;
extern "C" unsigned xr_state_gc_context()
{
    if (level_gc_profile::active_on_thread()) return 4;
    if (xr_smart_zone_inner_gc_context()) return 3;
    if (!npc_lua_detail::profile || !particle_cost::onRouteThread()) return 0;
    return npc_state_goap::depth ? 2u : 1u;
}
extern "C" u64 xr_state_gc_stamp()
{
    return particle_cost::timer();
}
extern "C" void xr_state_gc_record(unsigned context,unsigned kind,u64 start)
{
    if (kind>=npc_state_goap::CollectorKinds) return;
    const u64 elapsed=particle_cost::timer()-start;
    if (context==4) {
        level_gc_profile::step(kind,elapsed);
        return;
    }
    if (context==3) {
        xr_smart_zone_inner_gc_record(kind,elapsed);
        return;
    }
    npc_state_gc::window[kind].add(elapsed);
    if (context==2 && npc_state_goap::depth) npc_state_goap::sample.collector[kind].add(elapsed);
}
#include "../runtime/simulation/level-gc-slice-route.inc"
#include "../runtime/simulation/planner_cost.h"

namespace planner_cost {
u32 brainDepth;
u32 updateDepth;
PlanCounts plans[LevelCount];
particle_cost::Cost costs[LevelCount][Count];
}

namespace stalker_cost {
particle_cost::Cost costs[Count];
}

namespace particle_cost {
DWORD routeThread = 0;
u32 simulationDepth = 0;
Cost costs[Count];
}
extern int xr_texture_best_lod, xr_texture_worst_lod;
// The player uses the same residency policy on every visit to the tested level.
static bool sparseReads=false;
static bool openStream=false;
static bool cacheTrial=false,secondaryRoute=false,ampleRoute=false;
extern "C" bool xr_test_detail_residency(){return false;}
extern "C" void preview_vertex_cost(u64*);
extern "C" void xr_hotspot_detail_io(u64*);
extern "C" void xr_open_stream_policy(bool active){openStream=active;}
static unsigned visitIndex;
extern "C" bool geometry_sparse_requested(){return sparseReads || openStream;}
extern "C" bool xr_pressure_trial(){return true;}
extern "C" bool xr_test_order(){return true;}
extern "C" bool fused_upload_trial(){return false;}
extern "C" bool retain_small_reloads(){return false;}
static unsigned traceNextFrame;
extern "C" unsigned eviction_frame(){return traceNextFrame;}
extern "C" bool short_eviction_trial(){return false;}
extern "C" bool compare_full_geometry(){return true;}
extern "C" bool return_bank_trial(){return false;}
static bool cordonMeshReady;
extern "C" bool ready_extent_trial(){return cordonMeshReady;}
extern "C" bool mixed_turn_trial(){return false;}
// Inject a denied reserve request only. All other memory queries stay real.
extern "C" unsigned xr_test_reserve_available(unsigned bytes){
    const unsigned cap=85*1024*1024;return ampleRoute?bytes:(bytes<cap ? bytes : cap);
}
extern "C" bool preview_turn_reserve(){return sparseReads || openStream;}
extern "C" bool geometry_combined_reads(){return sparseReads || openStream;}
extern "C" bool preview_index_groups(){return sparseReads || openStream;}
static bool cordonMeshPool;
extern "C" bool cordon_mesh_pool_enabled(){return cordonMeshPool;}
extern "C" unsigned cordon_mesh_quantum(){return cordonMeshReady ? 512 : 1024;}
extern "C" unsigned preview_victim_depth(){return 3406;}
extern "C" bool preview_batch_reads(){return sparseReads || openStream;}
extern "C" bool preview_resident_indices(){return sparseReads || openStream;}
extern "C" bool preview_draw_lookup(){return sparseReads || openStream;}
extern "C" bool preview_detail_rows(){return true;}
static bool traceGeometry, retainVertexSpans;
static bool modelViews;
static bool nativeModelInputs, retainIndexEdges, indexEdgesArmed, vertexBatches, vertexGap, vertexGapDenied;
static bool earlyVertexExtent, packedIndexResponse;
extern "C" bool geometry_packed_index_response_enabled(){return packedIndexResponse;}
extern "C" bool geometry_vertex_seek_extent_enabled(){return earlyVertexExtent;}
extern "C" bool geometry_vertex_batch_enabled(){return vertexBatches;}
extern "C" bool geometry_vertex_gap_enabled(){return vertexGap;}
extern "C" bool geometry_vertex_gap_denied(){return vertexGapDenied;}
static bool spareBank, spareBankDenied, smartZoneTrace, schedulerDwell, smartZonePhases, smartZoneInner, smartZoneCollector, smartZoneFunctions, smartZoneIni;
static unsigned iniSessionMode;
static bool traceDwellSpikes;
extern "C" bool geometry_spare_bank_enabled(){return spareBank;}
extern "C" bool geometry_spare_bank_denied(){return spareBankDenied;}
extern "C" bool cordon_native_model_inputs(){return nativeModelInputs;}
static unsigned teleportPresent, modelProbePhase, modelProbePresent;
static u16 modelProbeTarget = u16(-1);
static Fvector probeOrigin, probeAxis;
extern "C" bool geometry_keep_vertex_spans(){return retainVertexSpans;}
static u32 geometryFrame=0xffffffffu;
extern "C" bool geometry_record_reads(){return traceGeometry;}
extern "C" unsigned geometry_turn_visit(){return visitIndex;}
extern "C" bool preview_group_reads(){return sparseReads || openStream;}
extern "C" unsigned preview_vertex_limit(unsigned normal){
    if(sparseReads && normal==16)return 17;
    return openStream && normal<=14 ? normal+2 : normal;}
extern "C" unsigned preview_admission(){return 0;}
extern "C" bool preview_pages(){return sparseReads || openStream;}
extern "C" bool preview_use_prefix(){return sparseReads || openStream;}
extern "C" bool preview_keep_tail(){return false;}
static bool splitVertexBanks, traceVertexBanks, quarterVertexBanks, mixedVertexBanks, bindProfile;
static bool treeIndexWindows, pinFarTreeIndices;
extern "C" bool xr_cordon_pin_far_tree_indices(){return pinFarTreeIndices;}
extern "C" bool xr_cordon_tree_index_windows(){return treeIndexWindows;}
extern "C" bool geometry_vertex_bank_mixed(){return mixedVertexBanks;}
extern "C" void xr_begin_cordon_bind_sample(bool);
extern "C" void xr_end_cordon_bind_sample(u64*);
#include "../runtime/spatial/particle_action_counts.h"
static bool particleActionCounts;
extern "C" { bool xr_sphere_random_accel_enabled=false; }
extern "C" bool xr_verify_sphere_random_accel(u64*);
extern "C" { bool xr_color_size_enabled=false; }
extern "C" bool xr_verify_particle_color_size(u64*);
extern "C" void xr_reset_color_size_counters();
extern "C" void xr_get_color_size_counters(u64*);
static bool verifyColorSize;
extern "C" { bool xr_fast_particle_color_enabled=false; }
extern "C" bool xr_verify_live_color_pack(u64*);
extern "C" void xr_reset_particle_color_counters();
extern "C" void xr_get_particle_color_counters(u64*);
static bool verifyColorPack;
extern "C" unsigned geometry_vertex_bank_parts(){return (quarterVertexBanks || mixedVertexBanks) ? 4u : splitVertexBanks ? 2u : 1u;}
extern "C" bool preview_split_banks(){return splitVertexBanks;}
extern "C" bool geometry_record_bank_draws(){return traceVertexBanks;}
extern "C" bool preview_source_lookup(){return sparseReads || openStream;}
extern "C" bool geometry_pin_vertices(){return false;}
extern "C" bool geometry_pin_indices(){return false;}
extern "C" unsigned geometry_range_limit(){return 0;}
// The scripted turn and per-draw trace belong to the automatic test.
extern "C" unsigned geometry_turn_step(){return geometryFrame;}
static bool partitionedRetention;
extern "C" bool geometry_partitioned_retention(){return partitionedRetention;}
extern "C" unsigned geometry_index_edge_frame(){
    if (retainIndexEdges && geometryFrame != 0xffffffffu && geometryFrame >= 2u * 64u)
        indexEdgesArmed = true;
    return indexEdgesArmed ? Device.dwFrame : 0;
}
extern "C" void check_turn_pose(){}
extern "C" void turn_request(u32,u32,u32,u32){}
extern "C" void xr_sample_frame_phases(u64 at,u64* out);
#include "../runtime/spatial/spatial_shadow_budget.h"
#include "../runtime/spatial/spatial_stream_wait.h"
extern "C" void xr_r1_pass_totals(u64* out);
extern "C" void xr_cordon_dynamic_profile(u64* out);
extern "C" void xr_cordon_sector_totals(u64* out);
extern "C" void xr_cordon_vertical_totals(u64* out);
extern "C" void xr_cordon_sector_enable(bool enabled);
extern "C" void xr_cordon_vertical_enable(bool enabled);
extern "C" void xr_cordon_sector_audit(bool enabled);
extern "C" void xr_cordon_vertical_audit(bool enabled);
extern "C" void xr_cordon_vertical_write_once(bool enabled);
extern "C" void xr_cordon_profile_unchanged_sectors(bool enabled);
extern "C" u64 xr_cordon_profile_sector_samples();
extern BOOL GodMode();
extern "C" void geometry_io_sample(unsigned long long* out);
extern "C" void xr_prepared_geometry_sample(unsigned long long* out);
extern "C" void xr_cordon_spatial_cover(float,float,u32);
extern "C" void geometry_chunk_totals(u64* out);
extern "C" void xr_cordon_geometry_open_policy_first(bool enable);
#include <stdio.h>
#include "../../xr_3da/CameraBase.h"
#include "../../xr_3da/Effector.h"
#include "../../xr_3da/CameraManager.h"
#include "../../xr_3da/xr_input.h"
#include "../runtime/render/cell-camera.h"
#include "../../xr_3da/Environment.h"
extern "C" DWORD xr_pcm_frame() {return Device.dwFrame;}
#include "../../xr_3da/xrGame/UIGameSP.h"
#include "../../xr_3da/xrGame/ui/UIPdaWnd.h"
#include "../../xr_3da/xrGame/HUDManager.h"
#include "../../xr_3da/xrGame/ui/UIInventoryWnd.h"
#include "../../xr_3da/xrGame/UICursor.h"
#include "../../xr_3da/xrGame/MainMenu.h"
#include "../../xr_3da/legacy_input_codes_xbox.h"
#include "session_preview_route_xbox.h"
extern void xr_input_enable_preview_selection_xbox(bool enabled);
extern bool xr_input_take_preview_next_xbox();
extern "C" void xr_cell_freeze(bool value);
extern "C" void xr_cell_read_stats(u32* out);
extern "C" void xr_cell_read_fade(u32* out);

extern void InitEngine();extern void InitConsole();extern void InitInput();
extern void Startup();extern void compute_build_id();
extern BOOL g_bIntroFinished;extern float g_fTimeFactor;
extern u64 g_qwStartGameTime, g_qwEStartGameTime;
typedef void ApplicationDecoder(const void*,const u32&,void*);
extern ApplicationDecoder* g_temporary_stuff;
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
extern "C" void xr_native_lifetime_begin();
extern "C" bool xr_native_lifetime_dump(LPCSTR path);
#endif

#include "../runtime/session/pressure-ring-events.inc"
#include "rain_presentation_config_xbox.h"
extern "C" void xr_player_set_rain_limit(unsigned);
extern "C" void xr_player_set_rain_presentation(float,float);
static const char* player_rain_policy(xr_rain_config_xbox::Settings& settings) {
    string_path filename;
    if (!FS.exist(filename,"$game_config$","xbox360_rain.ltx")) return "default";
    IReader* reader=FS.r_open(filename);
    if (!reader) return "invalid";
    const int size=reader->length();
    char data[4096];
    bool valid=false;
    if (size>0 && unsigned(size)<=sizeof(data)) {
        reader->r(data,size);
        valid=xr_rain_config_xbox::parse(data,size,settings);
    }
    FS.r_close(reader);
    return valid ? "config" : "invalid";
}

#include "../runtime/session/sdk-memory-owners.inc"
#include "../runtime/session/pda-page-stats.inc"
#include "../runtime/session/pressure-ring-frame.inc"
#include "../runtime/session/pressure-ring-music.inc"
#include "../runtime/memory/heap-regions.inc"
#include "../runtime/memory/core-pages.inc"
namespace {
char trace[2*1024*1024];u32 used=0,checks=0,failures=0,worker_returns=0,quit_acks=0;
bool overflow=false,stage_error=false;volatile LONG trace_lock=0;HANDLE journal=INVALID_HANDLE_VALUE;
void enter(){while(InterlockedCompareExchange(&trace_lock,1,0))Sleep(0);}
void leave(){InterlockedExchange(&trace_lock,0);}
void record(LPCSTR format,...)
{
    enter();
    if(!overflow){va_list args;va_start(args,format);int n=_vsnprintf(trace+used,sizeof(trace)-used,format,args);va_end(args);
        if(n<0 || u32(n)>=sizeof(trace)-used)overflow=true;else used+=u32(n);}
    leave();
}
#include "../runtime/session/lookup_fixture.inc"
#include "../runtime/session/asset_peak.inc"
u32 smoke_frames=0;
HANDLE startup_log=INVALID_HANDLE_VALUE;
u32 startup_lines=0;
bool startup_log_error=false;
bool immediate_route_log, measuring_route_log;
bool detailed_player_log;
u32 player_log_limit = 4096;

bool urgent_player_log(LPCSTR text)
{
    return text[0]=='!' || !strncmp(text,"STAGE ",6) ||
        strstr(text,"FATAL") || strstr(text,"FAIL") || strstr(text,"ERROR") ||
        strstr(text,"_REJECT") || strstr(text,"_FAULT") || strstr(text,"_EXIT") ||
        strstr(text,"_LIMIT") || strstr(text,"_BEGIN") || strstr(text,"_END");
}

bool include_player_log(LPCSTR text)
{
    if (detailed_player_log || urgent_player_log(text)) return true;
    return strncmp(text,"XCEL_UPDATE ",12) && strncmp(text,"~ OMF ",6) &&
        strncmp(text,"PLAYER_WPN_XML ",15) && strncmp(text,"PLAYER_ITEM_INFO ",17) &&
        strncmp(text,"R1_DDS_COMPACT ",15) && strncmp(text,"PFX_UPLOAD ",11);
}
char queued_startup_log[128*1024];
u32 queued_startup_bytes;

struct RouteLogCosts {
    u32 lines, bytes, writes, spills;
    u64 ticks;
};
RouteLogCosts route_log_costs;

void write_startup_bytes(const char* data, u32 length)
{
    LARGE_INTEGER start, end;
    if (measuring_route_log)
        QueryPerformanceCounter(&start);
    DWORD written=0;
    startup_log_error=!WriteFile(startup_log,data,length,&written,NULL) ||
        written!=length || !FlushFileBuffers(startup_log);
    if (measuring_route_log) {
        QueryPerformanceCounter(&end);
        ++route_log_costs.writes;
        route_log_costs.ticks+=end.QuadPart-start.QuadPart;
    }
}

void flush_queued_startup_lines()
{
    if (queued_startup_bytes && !startup_log_error && startup_log!=INVALID_HANDLE_VALUE)
        write_startup_bytes(queued_startup_log,queued_startup_bytes);
    queued_startup_bytes=0;
}

void start_route_log_window()
{
    enter();
    flush_queued_startup_lines();
    ZeroMemory(&route_log_costs,sizeof(route_log_costs));
    measuring_route_log=true;
    leave();
}

RouteLogCosts end_route_log_window()
{
    enter();
    measuring_route_log=false;
    const RouteLogCosts costs=route_log_costs;
    flush_queued_startup_lines();
    leave();
    return costs;
}

// A small persistent trace for physical launches that never reach main cleanup.
// The caller holds trace_lock; do not use the engine FS or log here.
void write_startup_line(LPCSTR text)
{
    if(startup_log==INVALID_HANDLE_VALUE || startup_log_error)return;
    char line[1050];
    const int length=sprintf_s(line,"%s\r\n",text);
    if (length<=0) {
        startup_log_error=true;
        return;
    }
    if (detailed_player_log || immediate_route_log || urgent_player_log(text)) {
        flush_queued_startup_lines();
        if (!startup_log_error) write_startup_bytes(line,length);
        return;
    }
    if (measuring_route_log) {
        ++route_log_costs.lines;
        route_log_costs.bytes+=length;
    }
    if (u32(length)>sizeof(queued_startup_log)-queued_startup_bytes) {
        if (measuring_route_log) ++route_log_costs.spills;
        flush_queued_startup_lines();
        if (startup_log_error) return;
    }
    CopyMemory(queued_startup_log+queued_startup_bytes,line,length);
    queued_startup_bytes+=length;
}

#if !defined(XR_SESSION_PREVIEW_MANUAL) && !defined(_DEBUG)
#include "session_preview_load_memory.h"
#endif
void close_startup_log(LPCSTR outcome)
{
    enter();
    if(startup_log!=INVALID_HANDLE_VALUE){
        measuring_route_log=false;
        flush_queued_startup_lines();
#if !defined(XR_SESSION_PREVIEW_MANUAL) && !defined(_DEBUG)
        write_load_memory(outcome);
#endif
        write_startup_line(outcome);
        flush_queued_startup_lines();
        if(!CloseHandle(startup_log))startup_log_error=true;
        startup_log=INVALID_HANDLE_VALUE;
    }
    leave();
}

const char startup_fault_path[]="game:\\session_preview_cycle_fault.log";
volatile LONG startup_fault_saved=0;
bool player_ready=false,smoke_inventory=false;
u32 player_frame=0,last_inventory_input=0,inventory_since=0,inventory_frames=0;
bool inventory_open=false,smoke_cursor_moved=false,smoke_menu_closed=false;

struct FrameWindow {
    u64 ticks,maximum;
    u32 intervals,over_33ms,over_50ms;
};
FrameWindow current_window,first_window,last_window;
u64 last_frame_tick=0,frame_frequency=0;

void sample_frame(u64 now)
{
    const u64 before=last_frame_tick;
    last_frame_tick=now;
    if(!before || now<=before)return;
    const u64 delta=now-before;
    current_window.ticks+=delta;
    if(delta>current_window.maximum)current_window.maximum=delta;
    ++current_window.intervals;
    if(delta>frame_frequency/30)++current_window.over_33ms;
    if(delta>frame_frequency/20)++current_window.over_50ms;
    if(current_window.intervals==300){
        last_window=current_window;
        if(!first_window.intervals)first_window=current_window;
        ZeroMemory(&current_window,sizeof(current_window));
    }
}

void trace_window(LPCSTR name,const FrameWindow& window)
{
    record("PLAYER_TIMING window=%s intervals=%u ticks=%I64u max_ticks=%I64u over_33ms=%u over_50ms=%u freq=%I64u\n",
        name,window.intervals,window.ticks,window.maximum,window.over_33ms,window.over_50ms,frame_frequency);
}

CUIGameSP* single_game_ui()
{
    if(!g_hud)return NULL;
    CUI* ui=g_hud->GetUI();
    return ui?dynamic_cast<CUIGameSP*>(ui->UIGame()):NULL;
}

// Best effort only. Keep the original exception disposition, and avoid the
// engine log and its locks because the exception may have interrupted a write.
LONG startup_exception(EXCEPTION_POINTERS* exception)
{
    if(!exception || !exception->ExceptionRecord ||
        InterlockedCompareExchange(&startup_fault_saved,1,0))return EXCEPTION_CONTINUE_SEARCH;

    const EXCEPTION_RECORD& record=*exception->ExceptionRecord;
    const CONTEXT* registers=exception->ContextRecord;
    const bool has_access=record.ExceptionCode==EXCEPTION_ACCESS_VIOLATION &&
        record.NumberParameters>=2;
    char line[640];
    const int length=sprintf_s(line,
        "PLAYER_EXCEPTION phase=%s code=%08x address=%08x pc=%08x lr=%08x sp=%08x access=%u target=%08x\r\n"
        "PLAY_CONTEXT frame=%u inventory_open=%u inventory_since=%u last_inventory_input=%u inventory_frames=%u freq=%I64u\r\n"
        "PLAY_TIMING first=%u/%I64u/%I64u last=%u/%I64u/%I64u current=%u/%I64u/%I64u\r\n",
        player_ready?"play":"startup",
        u32(record.ExceptionCode),u32(reinterpret_cast<ULONG_PTR>(record.ExceptionAddress)),
        registers?u32(registers->Iar):0,registers?u32(registers->Lr):0,
        registers?u32(registers->Gpr1):0,has_access?u32(record.ExceptionInformation[0]):~0u,
        has_access?u32(record.ExceptionInformation[1]):0,
        player_frame,inventory_open?1u:0u,inventory_since,last_inventory_input,inventory_frames,frame_frequency,
        first_window.intervals,first_window.ticks,first_window.maximum,
        last_window.intervals,last_window.ticks,last_window.maximum,
        current_window.intervals,current_window.ticks,current_window.maximum);
    HANDLE file=CreateFileA(startup_fault_path,GENERIC_WRITE,FILE_SHARE_READ,NULL,
        CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file!=INVALID_HANDLE_VALUE){
        DWORD written=0;
        if(length>0 && WriteFile(file,line,DWORD(length),&written,NULL) && written==DWORD(length))
        {
#if !defined(XR_SESSION_PREVIEW_MANUAL) && !defined(_DEBUG)
            MEMORYSTATUS system={sizeof(MEMORYSTATUS)};
            GlobalMemoryStatus(&system);
            char memory[160];
            const int count=sprintf_s(memory,"FAULT_MEMORY free_bytes=%u r30=%08x r31=%08x\r\n",
                unsigned(system.dwAvailPhys),registers?u32(registers->Gpr30):0,registers?u32(registers->Gpr31):0);
            if(count>0)WriteFile(file,memory,DWORD(count),&written,NULL);
#endif
            FlushFileBuffers(file);
        }
        CloseHandle(file);
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

void run_with_startup_exception_trace()
{
    __try {
        Startup();
    } __except(startup_exception(GetExceptionInformation())) {
        // The filter always lets the platform continue exception dispatch.
    }
}

volatile LONG cordon_restore_done=0;
bool cordon_optimized=true;
bool cordon_audit=false;
void core_log(LPCSTR text)
{
    if (strstr(text,"* Game cordon_route is successfully loaded")) InterlockedExchange(&cordon_restore_done,1);
    enter();
    if(!strcmp(text,"XBOX_DEVICE_RUN_RETURN worker_joined=1 notifications_closed=1"))++worker_returns;
    if(!strcmp(text,"XBOX_DEVICE_EXIT_REQUEST reason=KERNEL:quit (application cleanup complete)"))++quit_acks;
#if !defined(XR_SESSION_PREVIEW_MANUAL) && !defined(_DEBUG)
    sample_transition_message(text);
#endif
    if(strstr(text,"spawn registry") || strstr(text,"new game") || strstr(text,"New game") || strstr(text,"Saving") || strstr(text,"ALIFE_") || strstr(text,"SPAWN_IMPORT")){
        MEMORYSTATUS m;m.dwLength=sizeof(m);GlobalMemoryStatus(&m);
        char sample[384];sprintf_s(sample,"ALIFE_MEMORY free=%u event=%.280s",m.dwAvailPhys,text);
        write_startup_line(sample);
    }
    if(startup_log!=INVALID_HANDLE_VALUE && startup_lines<player_log_limit && include_player_log(text)){
        ++startup_lines;
        write_startup_line(text);
#if !defined(XR_SESSION_PREVIEW_MANUAL) && !defined(_DEBUG)
        sample_loading_message(text);
#endif

        if(startup_lines==player_log_limit)write_startup_line("STARTUP_LOG_LIMIT");
    }
    leave();record("CORE %s\n",text);
}
void stage(LPCSTR name,u32 cycle)
{
    char row[128];int n=sprintf_s(row,sizeof(row),"STAGE cycle=%u name=%s\n",cycle,name);DWORD written=0;
    if(n<=0 || !WriteFile(journal,row,DWORD(n),&written,NULL) || written!=DWORD(n))stage_error=true;
    if(n>0){
        record("%s",row);
        row[n-1]=0;
        enter();write_startup_line(row);
#if !defined(XR_SESSION_PREVIEW_MANUAL) && !defined(_DEBUG)
        write_load_memory(name);
#endif
        leave();
    }
}
void check(bool value,LPCSTR name,u32 cycle){++checks;if(!value)++failures;record("CHECK %s index=%u name=%s cycle=%u\n",value?"PASS":"FAIL",checks,name,cycle);}
bool absent()
{
    return !xr_FS && !xr_EFS && !pSettings && !pGameIni && !Console && !pInput && !::Sound && !::Render &&
        !Engine.External.pCreate && !Engine.External.pDestroy && !Device.b_is_Ready && !HW.pDevice &&
        !Device.Resources && !Device.Statistic && !pApp && !g_pGamePersistent && !g_pGameLevel && !g_ai_space && !g_object_factory && g_fTimeFactor<0.f;
}
bool write_trace()
{
    HANDLE file=CreateFileA("game:\\session_preview_cycle_result.txt",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return false;DWORD written=0;
    const BOOL ok=WriteFile(file,trace,used,&written,NULL);const BOOL closed=CloseHandle(file);return ok && written==used && closed;
}
xr_session_preview_cycle::Route preview_route;

const xr_session_preview_cycle::Anchor& requested_map(unsigned visit)
{
    return preview_route[visit];
}

struct CordonStop {
    const char* name;
    float x,y,z,heading;
    const char* prefix;
};
#include "../runtime/session/cordon_route_anchors.h"
#include "../runtime/session/round-trip-points.h"
#include "../runtime/session/cordon_worker_stats.h"

#include "../runtime/session/dwell_spike_trace.inc"
extern "C" void xr_alife_info_text_options(bool enabled, bool verify);
extern "C" void xr_alife_info_text_stats(u32 (&out)[3]);
extern "C" void xr_cordon_story_info_options(bool enabled, bool verify);
extern "C" void xr_cordon_story_info_pin_keys(bool enabled);
extern "C" void xr_alife_slice_enable(bool enabled);
#include "../runtime/simulation/alife-drain-trace.h"
extern "C" void xr_alife_deferred_tick_enable(bool enabled, bool wide);
extern "C" void xr_alife_slice_limit(u32 milliseconds);
extern "C" void xr_alife_catchup_enable(bool enabled);
extern "C" u32 xr_alife_catchup_count();
extern "C" void xr_alife_deferred_queue_stats(u32 (&out)[2]);
extern "C" void xr_alife_deferred_tick_stats(u32 (&out)[9]);
extern "C" void xr_alife_respawn_continuation_enable(bool enabled);
extern "C" void xr_alife_respawn_continuation_stats(u32 (&out)[6]);
extern "C" unsigned xr_alife_respawn_overlay_loads();
extern "C" void xr_alife_slice_stats(u32 (&out)[13]);
extern "C" void xr_cordon_story_info_stats(u32 (&out)[3]);
#include "../runtime/simulation/alife-brain-phases.h"
extern "C" void xr_alife_gate_inactive_respawn_trace(bool enabled);
#include "../runtime/render/dds-timing.inc"
#include "../runtime/render/r1-dds-ahead.h"
#include "../runtime/render/compact-tail-profile.h"
#include "../runtime/render/r1-queue-breakdown.h"
#include "../runtime/render/r1-batch-lookup.h"
#include "../runtime/session/primary-bone-key-profile.h"
#include "../runtime/render/dds-fallback-trace.h"
#include "../runtime/render/r1-bind-spike.inc"
extern "C" void xr_zone_admission_dispatch(u32 (&out)[2]);

extern "C" void xr_r1_detail_cost_snapshot(u64 (&out)[5]);
extern "C" void xr_r1_opaque_measure(bool enabled);
extern "C" void xr_r1_opaque_cost(u64 (&out)[9]);
extern "C" u64 xr_r1_detail_lod_ticks();
extern "C" void xr_r1_hom_select(bool reuse_view);
extern "C" void xr_r1_static_hom_select(unsigned mode);
extern "C" void xr_r1_static_hom_cost(u64 (&out)[2]);
extern "C" void xr_r1_hom_cost(u64 (&out)[2]);

extern "C" void xr_cordon_spatial_scene_query(float x, float z);
static bool fog_no_alife;
static bool cell_pack, cell_manual, cell_profile_fog, cell_fade_probe, cell_resource_profile;
#include "engine_doug_lea_xbox.h"
#include "xrRender_R1/r1_doug_lea_xbox.h"
#include "xrGame/doug_lea_memory_allocator.h"
static bool gameplay_memory_probe,gameplay_motion_residency,gameplay_motion_reclaim,gameplay_route_frame_cost,gameplay_route_arenas;
static bool gameplay_route_scheduler,gameplay_route_trim_game,gameplay_route_r1_cost;
extern "C" bool xr_sound_performance(DWORD*,DWORD*,DWORD*,DWORD*);
static volatile LONG64 weather_acquire_ticks;
extern "C" void xr_weather_acquire_ticks(long long ticks) {
    InterlockedExchangeAdd64(&weather_acquire_ticks,ticks);
}
static bool gameplay_auto, gameplay_manual, gameplay_pistol_probe, gameplay_menu_probe, gameplay_atp_profile, gameplay_atp_auto, gameplay_npc_stress, gameplay_saved_menu_probe, gameplay_menu_idle_probe;
extern "C" unsigned xr_shared_key_batches;
extern "C" void xr_atp_test_inactive_reserve(unsigned bytes);
static bool fog_round_trip;
static bool npp_round_trip;
static bool prepared_dry_weather;
static unsigned fog_percent = 100;

static bool fog_flag(const char* path)
{
    const HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    CloseHandle(file);
    return true;
}

class Observer:public pureAppStart,public pureAppEnd,public pureFrame {
public:
    u32 cycle,starts,ends,frames;bool vm_ready,graphics_ready,ended_clean,level_actor_ready,quit_queued; LARGE_INTEGER started,frequency;
    explicit Observer(u32 value):cycle(value),starts(0),ends(0),frames(0),vm_ready(false),graphics_ready(false),ended_clean(false),level_actor_ready(false),quit_queued(false),completed(0),capture_count(0),main_menu_frames(0),running(false),valid_frames(true),movement_seen(false),camera_seen(false),captures_ok(true),holding(false),camera_base_set(false),pad_buttons(0),visit(0),finished_visits(0),map_frame(0),moved_frame(0),visit_menu_frames(0){route_step=0;reload_placed=anomaly_pending=anomaly_entered=camera_sweep=sweep_checked=false;
        reset_route_window();menuSteps=0;cell_frame=cell_reads=cell_updates=0;cell_flying=false;
        ZeroMemory(&first_counts,sizeof(first_counts));ZeroMemory(&last_counts,sizeof(last_counts));QueryPerformanceCounter(&started);QueryPerformanceFrequency(&frequency);}
    bool original_god;
    struct BenchmarkProfile {
        int auto_lod, lod, best_lod, worst_lod;
        float density;
        bool saved;
        BenchmarkProfile() : auto_lod(-1),lod(-1),density(-1.f),saved(false) {}

        bool apply() {
            int low=0,high=0;
            float minimum=0.f,maximum=0.f;
            Console->GetInteger("texture_lod_auto",auto_lod,low,high);
            Console->GetInteger("texture_lod",lod,low,high);
            Console->GetFloat("r__detail_density",density,minimum,maximum);
            if (auto_lod<0 || lod<0 || density<0.f) return false;
            saved=true;
            best_lod=xr_texture_best_lod;
            worst_lod=xr_texture_worst_lod;
            // The world DDS streaming and low-memory fallback use the same
            // enable flag as the automatic quality selection.
            Console->Execute("texture_lod_range 4 4");
            Console->Execute("texture_lod_auto 1");
            Console->Execute("texture_lod 4");
            Console->Execute("r__detail_density 0.35");
            int active_auto=-1,active_lod=-1;
            float active_density=-1.f;
            Console->GetInteger("texture_lod_auto",active_auto,low,high);
            Console->GetInteger("texture_lod",active_lod,low,high);
            Console->GetFloat("r__detail_density",active_density,minimum,maximum);
            const bool ok=active_auto==1 && active_lod==4 && xr_texture_best_lod==4 &&
                xr_texture_worst_lod==4 && _abs(active_density-.35f)<EPS &&
                Device.dwWidth==1280 && Device.dwHeight==720;
            record("CORDON_BENCH_PROFILE restored=0 auto=%d lod=%d density=%.3f width=%u height=%u prior_auto=%d prior_lod=%d prior_density=%.3f range=%d/%d prior_range=%d/%d ok=%u\n",
                active_auto,active_lod,active_density,Device.dwWidth,Device.dwHeight,auto_lod,lod,density,
                xr_texture_best_lod,xr_texture_worst_lod,best_lod,worst_lod,ok ? 1u : 0u);
            return ok;
        }

        bool restore() {
            if (!saved) return true;
            char command[64];
            sprintf_s(command,"texture_lod %d",lod);
            Console->Execute(command);
            sprintf_s(command,"r__detail_density %.8g",density);
            Console->Execute(command);
            sprintf_s(command,"texture_lod_range %d %d",best_lod,worst_lod);
            Console->Execute(command);
            sprintf_s(command,"texture_lod_auto %d",auto_lod);
            Console->Execute(command);
            int low=0,high=0,active_auto=-1,active_lod=-1;
            float minimum=0.f,maximum=0.f,active_density=-1.f;
            Console->GetInteger("texture_lod_auto",active_auto,low,high);
            Console->GetInteger("texture_lod",active_lod,low,high);
            Console->GetFloat("r__detail_density",active_density,minimum,maximum);
            const bool ok=active_auto==auto_lod && active_lod==lod &&
                xr_texture_best_lod==best_lod && xr_texture_worst_lod==worst_lod &&
                _abs(active_density-density)<EPS;
            record("CORDON_BENCH_PROFILE restored=1 auto=%d lod=%d density=%.3f range=%d/%d ok=%u\n",
                active_auto,active_lod,active_density,xr_texture_best_lod,xr_texture_worst_lod,ok ? 1u : 0u);
            saved=false;
            return ok;
        }
    } benchmark;
    void attach(){Device.seqAppStart.Add(this,REG_PRIORITY_LOW);Device.seqAppEnd.Add(this,REG_PRIORITY_LOW);Device.seqFrame.Add(this,REG_PRIORITY_HIGH+2000);}
    virtual void OnAppStart()
    {
        ++starts;stage("real_AppStart",cycle);
        original_god=psActorFlags.test(AF_GODMODE);
        // MASTER_GOLD omits the console alias. Change only the test actor flag.
        psActorFlags.set(AF_GODMODE,gameplay_manual ? FALSE : TRUE);
        graphics_ready=Device.b_is_Ready && HW.pDevice && Device.Resources && Device.Statistic && ::Render && ::Sound && pApp && g_pGamePersistent;
        if(g_ai_space && g_object_factory){
            lua_State* L=g_ai_space->script_engine().lua();
            if(L){const int top=lua_gettop(L);lua_getglobal(L,"vector");const int vector_type=lua_type(L,-1);lua_getglobal(L,"game_object");const int object_type=lua_type(L,-1);lua_getglobal(L,"level");const int level_type=lua_type(L,-1);lua_settop(L,top);
                vm_ready=vector_type==LUA_TUSERDATA && object_type==LUA_TUSERDATA && level_type==LUA_TTABLE;
                record("GAME_VM cycle=%u vector_type=%d object_type=%d level_type=%d stack_restored=%u\n",cycle,vector_type,object_type,level_type,lua_gettop(L)==top?1:0);
                Msg("APPLICATION_GAME_VM cycle=%u vector_type=%d object_type=%d level_type=%d stack_restored=%u",cycle,vector_type,object_type,level_type,lua_gettop(L)==top?1:0);}
        }
        MEMORYSTATUS memory;memory.dwLength=sizeof(memory);GlobalMemoryStatus(&memory);
        record("APP_START cycle=%u graphics=%u vm=%u available_physical=%u\n",cycle,graphics_ready?1:0,vm_ready?1:0,memory.dwAvailPhys);
        Msg("APPLICATION_APP_START cycle=%u graphics=%u vm=%u available_physical=%u",cycle,graphics_ready?1:0,vm_ready?1:0,memory.dwAvailPhys);
    }
    bool manual_menu_only() const
    {
        return gameplay_manual && !gameplay_saved_menu_probe && saved_menu.menu_frame &&
            !saved_menu.saw_level && !running;
    }
    virtual void OnAppEnd(){
        if (gameplay_manual) gameplay_manual_report();
        if (dwellStart && !dwellDone) {
            if (traceDwellSpikes) {
                xr_restriction_trace_end();
                xr_sector_trace_configure(false);
                xr_spatial_origin_end(NULL);
                xr_sound_source_trace_enable(false);
                xr_sound_lookup_enable(false);
                xr_worker_callbacks_enable(false);
                xr_alife_measure_enable(false);
                xr_respawn_spawn_trace_enable(false);
            }
            scheduler_detail::endWindow();
            scheduler_dwell::end();
            if (smartZonePhases) xr_smart_zone_phases_end();
            if (smartZoneInner) xr_smart_zone_inner_end();
            if (smartZoneFunctions) xr_smart_zone_profile_end();
            dwellDone = true;
        }
        if (iniSessionMode) {
            const script_ini_reuse::SessionStats s=xr_script_ini_session_stats();
            record("CORDON_INI_SESSION mode=%u scopes=%u requests=%u reads=%u hits=%u rejected=%u peak_bytes=%u aborted=%u ticks=%I64u\n",
                iniSessionMode,s.scopes,s.requests,s.reads,s.hits,s.rejected,s.peakBytes,s.aborted,s.ticks);
            xr_script_ini_configure(0);
        }
        if (smartZoneInner || iniSessionMode) {
            const bool passed=xr_script_ini_fixture();
            record("SMART_ZONE_INI_FIXTURE ok=%u\n",unsigned(passed));
            valid_frames=passed && valid_frames;
        }
        valid_frames=benchmark.restore() && valid_frames;
        psActorFlags.set(AF_GODMODE,original_god ? TRUE : FALSE);
        u64 totals[11];
        xr_cordon_dynamic_profile(totals);
        record("CORDON_SECTOR_FRAME_TOTALS samples=%I64u candidates=%I64u\n",
            xr_cordon_profile_sector_samples(),totals[9]);
        u64 sector[4], vertical[3];
        xr_cordon_sector_totals(sector);
        xr_cordon_vertical_totals(vertical);
        record("CORDON_SECTOR_VERIFY queries=%I64u hits=%I64u cache_audits=%I64u cache_mismatches=%I64u vertical_queries=%I64u vertical_audits=%I64u vertical_mismatches=%I64u\n",
            sector[0],sector[1],sector[2],sector[3],vertical[0],vertical[1],vertical[2]);
        if (cordon_optimized && !manual_menu_only()) {
            valid_frames = valid_frames && sector[0] && !sector[3] && !vertical[2];
            if (cordon_audit) valid_frames = valid_frames && sector[2] && vertical[1];
            else valid_frames = valid_frames && !sector[2] && !vertical[1];
        } else valid_frames = valid_frames && !sector[0] && !vertical[0];
        last_counts=xr_session_observe_xbox::snapshot();++ends;stage("real_AppEnd",cycle);ended_clean=!g_ai_space && !g_object_factory;record("APP_END cycle=%u ai_factory_clear=%u\n",cycle,ended_clean?1:0);}
    u32 menuSteps;
    u16 watchedNpc;
    u64 firstSwitch, firstWorldTime;
    LONGLONG priorFrame, maxDelta, totalDelta;
    u32 intervalCount, above50, worstFrame, minFree;
    void measure_cordon_frame(LARGE_INTEGER now)
    {
        if (completed == 1) {
            priorFrame = maxDelta = totalDelta = 0;
            intervalCount = above50 = worstFrame = 0;
            minFree = u32(-1);
            firstWorldTime = ai().alife().time_manager().game_time();
        }
        MEMORYSTATUS memory;
        memory.dwLength = sizeof(memory);
        GlobalMemoryStatus(&memory);
        if (memory.dwAvailPhys < minFree) minFree = memory.dwAvailPhys;
        // The previous callback at 480 requested a synchronous player save.
        if (priorFrame && completed != 481 && now.QuadPart > priorFrame) {
            const LONGLONG delta = now.QuadPart - priorFrame;
            ++intervalCount;
            totalDelta += delta;
            if (delta > maxDelta) { maxDelta = delta; worstFrame = completed; }
            if (delta * 20 > frequency.QuadPart) ++above50;
        }
        priorFrame = now.QuadPart;
        if (completed == 600) {
            const u64 gameTime = ai().alife().time_manager().game_time();
            const double ms = 1000. / double(frequency.QuadPart);
            Msg("ALIFE_PLAY_TIMING intervals=%u mean_ms=%.3f max_ms=%.3f worst_frame=%u over50=%u min_free=%u time_start=%I64u time_end=%I64u",
                intervalCount, intervalCount ? double(totalDelta)*ms/intervalCount : 0.,
                double(maxDelta)*ms, worstFrame, above50, minFree, firstWorldTime, gameTime);
            valid_frames = valid_frames && gameTime > firstWorldTime && intervalCount == 598;
        }
    }
    bool npcUpdated;
    WORD pad_buttons;
    u32 visit,finished_visits,map_frame,moved_frame,visit_menu_frames;
    u32 completed,capture_count,main_menu_frames;
    bool running,valid_frames,movement_seen,camera_seen,captures_ok,holding,camera_base_set;
    Fvector initial_position,initial_camera;
    LARGE_INTEGER ready_time;
    u32 play_samples, minimum_available, minimum_frame, interval_count;
    LONGLONG previous_tick, interval_ticks, longest_interval;
    u64 previousIo[4], mapReads, mapBytes, mapIoTicks;
    u32 over33,over50,over100;
    struct MotionSample {
        u32 intervals, over50, over100;
        u64 ticks, longest, reads, bytes, ioTicks;
    } motion[4];
    struct SlowFrame {
        u64 interval,phaseTicks,passTicks,ioTicks,bytes;
        u32 frame,mode,phase,pass;
        Fvector position;
    } slow[4];
    u64 previousPhases[9],previousPasses[18];
    u32 unbalancedPhases;
    void observe_slow_frame(u64 interval,const Fvector& point,u32 mode,const u64* io,const u64* phases,const u64* passes) {
        u64 sum=0,phaseTicks=0,passTicks=0;
        u32 phase=0,pass=0;
        for(u32 j=0;j<9;++j) {
            const u64 ticks=phases[j]-previousPhases[j];
            sum+=ticks;
            if(ticks>phaseTicks){phaseTicks=ticks;phase=j;}
        }
        if(sum!=interval){++unbalancedPhases;return;}
        if(interval<=(u64)frequency.QuadPart/20 || interval<=slow[3].interval)return;
        for(u32 k=0;k<18;++k) {
            const u64 ticks=passes[k]-previousPasses[k];
            if(ticks>passTicks){passTicks=ticks;pass=k;}
        }
        u32 slot=3;
        while(slot && interval>slow[slot-1].interval){slow[slot]=slow[slot-1];--slot;}
        SlowFrame& f=slow[slot];
        f.frame=map_frame;f.mode=mode;f.position=point;f.interval=interval;
        f.phase=phase;f.phaseTicks=phaseTicks;f.pass=pass;f.passTicks=passTicks;
        f.ioTicks=io[2]-previousIo[2];f.bytes=io[1]-previousIo[1];
    }
    Fvector previousPoint,previousDirection,walkStart;
    u64 previousDetail[2],previousVertex[15];
    unsigned sweepMask[2],walkLeg;
    u64 walkVertex[15],walkIo[4];
    float walkedLegs;
    void sample_play(LARGE_INTEGER now,const Fvector& point) {
        u64 phases[9],passes[18];
        xr_sample_frame_phases(now.QuadPart,phases);xr_r1_pass_totals(passes);
        u64 vertex[15];preview_vertex_cost(vertex);
        u64 detail[2];xr_hotspot_detail_io(detail);
        u64 io[4];geometry_io_sample(io);
        MEMORYSTATUS memory;
        memory.dwLength=sizeof(memory);
        GlobalMemoryStatus(&memory);
        if (!play_samples || memory.dwAvailPhys<minimum_available) {
            minimum_available=memory.dwAvailPhys;
            minimum_frame=map_frame;
        }
        ++play_samples;
        if (previous_tick && now.QuadPart>previous_tick) {
            const LONGLONG interval=now.QuadPart-previous_tick;
            const float dx=point.x-previousPoint.x,dy=point.y-previousPoint.y,dz=point.z-previousPoint.z;
            const bool moved=dx*dx+dy*dy+dz*dz>0.000025f;
            const bool turned=previousDirection.dotproduct(Device.vCameraDirection)<0.9999939f;
            const u32 mode=(moved?1:0)+(turned?2:0);
            observe_slow_frame(interval,point,mode,io,phases,passes);
            MotionSample& sample=motion[mode];
            ++sample.intervals;sample.ticks+=interval;
            if(u64(interval)>sample.longest)sample.longest=interval;
            if(interval*20>frequency.QuadPart)++sample.over50;
            if(interval*10>frequency.QuadPart)++sample.over100;
            sample.reads+=io[0]-previousIo[0];sample.bytes+=io[1]-previousIo[1];sample.ioTicks+=io[2]-previousIo[2];
            mapReads+=io[0]-previousIo[0]; mapBytes+=io[1]-previousIo[1]; mapIoTicks+=io[2]-previousIo[2];
            if(interval*30>frequency.QuadPart) ++over33;
            if(interval*20>frequency.QuadPart) ++over50;
            if(interval*10>frequency.QuadPart) ++over100;
#ifndef XR_SESSION_PREVIEW_MANUAL
            if(map_frame>393)record("WF %u %I64u\n",map_frame,u64(interval));
            else if(preview_route.size()<=9)record("HF v=%u f=%u t=%I64u io=%I64u b=%I64u d=%I64u row=%I64u rb=%I64u convert=%I64u input_bytes=%I64u wait=%I64u lock=%I64u seekread=%I64u n0=%I64u n1=%I64u n2=%I64u b0=%I64u b1=%I64u b2=%I64u t0=%I64u t1=%I64u t2=%I64u packed=%I64u\n",visit,map_frame,u64(interval),io[2]-previousIo[2],io[1]-previousIo[1],passes[9]-previousPasses[9],detail[0]-previousDetail[0],detail[1]-previousDetail[1],vertex[1]-previousVertex[1],vertex[4]-previousVertex[4],vertex[2]-previousVertex[2],vertex[3]-previousVertex[3],vertex[0]-previousVertex[0],vertex[5]-previousVertex[5],vertex[6]-previousVertex[6],vertex[7]-previousVertex[7],vertex[8]-previousVertex[8],vertex[9]-previousVertex[9],vertex[10]-previousVertex[10],vertex[11]-previousVertex[11],vertex[12]-previousVertex[12],vertex[13]-previousVertex[13],vertex[14]-previousVertex[14]);
#endif
            ++interval_count;
            interval_ticks+=interval;
            if (interval>longest_interval) longest_interval=interval;
        }
        previousPoint=point;previousDirection=Device.vCameraDirection;
        CopyMemory(previousPhases,phases,sizeof(phases));CopyMemory(previousPasses,passes,sizeof(passes));
        CopyMemory(previousVertex,vertex,sizeof(vertex));
        CopyMemory(previousDetail,detail,sizeof(detail));
        CopyMemory(previousIo,io,sizeof(io));
        previous_tick=now.QuadPart;
    }
    void report_play_samples() {
        if (!play_samples) return;
        const double milliseconds=1000./double(frequency.QuadPart);
        record("CYCLE_PLAY_PROFILE visit=%u name=%s samples=%u min_available=%u min_frame=%u intervals=%u mean_ms=%.4f max_ms=%.4f\n",
            visit,requested_map(visit).level,play_samples,minimum_available,minimum_frame,interval_count,
            interval_count?milliseconds*double(interval_ticks)/interval_count:0.,milliseconds*double(longest_interval));
        record("MAP_PERFORMANCE visit=%u name=%s intervals=%u over33=%u over50=%u over100=%u fills=%I64u bytes=%I64u io_ticks=%I64u hz=%I64d\n",
            visit,requested_map(visit).level,interval_count,over33,over50,over100,mapReads,mapBytes,mapIoTicks,frequency.QuadPart);
        const char* labels[]={"still","move","turn","move_turn"};
        for(u32 i=0;i<4;++i){
            const MotionSample& m=motion[i];
            record("MOTION_PROFILE name=%s group=%s frames=%u ticks=%I64u max_ticks=%I64u over50=%u over100=%u fills=%I64u bytes=%I64u io_ticks=%I64u hz=%I64d\n",
                requested_map(visit).level,labels[i],m.intervals,m.ticks,m.longest,m.over50,m.over100,m.reads,m.bytes,m.ioTicks,frequency.QuadPart);
        }
        record("MAP_PHASE_CHECK name=%s intervals=%u unbalanced=%u\n",requested_map(visit).level,interval_count,unbalancedPhases);
        for(u32 k=0;k<4 && slow[k].interval;++k) {
            const SlowFrame& f=slow[k];
            record("MAP_SLOW_FRAME name=%s frame=%u group=%s x=%.2f y=%.2f z=%.2f dt_ms=%.3f phase=%u phase_ms=%.3f pass=%u pass_ms=%.3f geom_ms=%.3f bytes=%I64u\n",
                requested_map(visit).level,f.frame,labels[f.mode],f.position.x,f.position.y,f.position.z,
                double(f.interval)*milliseconds,f.phase,double(f.phaseTicks)*milliseconds,f.pass,
                double(f.passTicks)*milliseconds,double(f.ioTicks)*milliseconds,f.bytes);
        }
        play_samples=0;
    }
    xr_session_observe_xbox::Snapshot first_counts,last_counts;
    void stop(CActor* actor) {
        if(holding && actor)actor->IR_OnKeyboardRelease(kFWD);
        holding=false;Console->Execute("quit");quit_queued=true;
    }
    bool valid_actor(CLevel* level,CActor* actor) {
        if(!level || !level->bReady || !g_loading_events.empty() || !level->game || !level->Server ||
            !level->game_configured || !actor || !actor->getEnabled() || !actor->Ready() || !actor->g_Alive() ||
            level->CurrentControlEntity()!=actor || !actor->UsedAI_Locations() || !_valid(actor->Position()))return false;
        CCharacterPhysicsSupport* support=actor->character_physics_support();
        CPHMovementControl* movement=support?support->movement():NULL;
        if(!movement || !movement->CharacterExist())return false;
        const u32 node=actor->ai_location().level_vertex_id(),game=actor->ai_location().game_vertex_id();
        return ai().get_level_graph() && ai().get_game_graph() && ai().get_cross_table() &&
            ai().level_graph().valid_vertex_id(node) && ai().game_graph().valid_vertex_id(GameGraph::_GRAPH_ID(game)) &&
            ai().cross_table().vertex(node).game_vertex_id()==game;
    }
    bool capture(u32 step) {
        previous_tick=0; // Exclude the interval containing synchronous BMP readback and USB writes.
        LARGE_INTEGER begin,end;QueryPerformanceCounter(&begin);
        u32 width=0,height=0;
        char path[128];
#ifdef XR_SESSION_PREVIEW_MANUAL
        sprintf_s(path,"game:\\captures\\preview_%s_%I64u.bmp",requested_map(visit).level,u64(begin.QuadPart));
#else
        sprintf_s(path,"game:\\captures\\session_c%u_s%03u.bmp",cycle,step);
#endif
        HRESULT hr;
#ifdef XR_SESSION_PREVIEW_MANUAL
        hr=xr_preview_bmp::capture(HW.pDevice,path,width,height);
#else
        for(unsigned suffix=0;;) {
            hr=xr_preview_bmp::capture(HW.pDevice,path,width,height);
            if(hr!=HRESULT_FROM_WIN32(ERROR_FILE_EXISTS) && hr!=HRESULT_FROM_WIN32(ERROR_ALREADY_EXISTS))
                break;
            // Existing evidence belongs to a previous run. Skip occupied names
            // without reacquiring the front buffer. The writer still uses CREATE_NEW.
            do {
                sprintf_s(path,"game:\\captures\\session_c%u_s%03u_r%u.bmp",cycle,step,++suffix);
            } while(GetFileAttributesA(path)!=DWORD(-1));
        }
#endif
        QueryPerformanceCounter(&end);
        record("CAPTURE cycle=%u step=%u presented=%u ok=%u hr=%08x width=%u height=%u seconds=%.9g path=%s raw_front=1 gamma_applied=0\n",cycle,step,Device.dwFrame-1,SUCCEEDED(hr)?1:0,u32(hr),width,height,double(end.QuadPart-begin.QuadPart)/double(frequency.QuadPart),path);
        return SUCCEEDED(hr);
    }
#ifdef XR_SESSION_PREVIEW_MANUAL
    bool death_seen;

    void advance_manual_map(bool advance, const xr_session_preview_cycle::Anchor& map, LARGE_INTEGER now)
    {
        if (!advance || Console->bVisible || Device.Paused())
            return;
        CMainMenu* menu=MainMenu();
        CUIGameSP* ui=single_game_ui();
        if ((menu && menu->IsActive()) || (ui && ui->InventoryMenu && ui->InventoryMenu->IsShown()))
            return;
        valid_frames=valid_frames && manual_updates_valid();
        report_play_samples();
        record("CYCLE_MANUAL_ADVANCE name=%s frames=%u movement=%u camera=%u\n",
               map.level,map_frame,movement_seen?1u:0u,camera_seen?1u:0u);
        visit=(visit+1)%(preview_route.size()-1);
        running=false;
        map_frame=visit_menu_frames=0;
        movement_seen=camera_seen=false;
        last_frame_tick=0;
        started=now;
        request_map(visit,true);
    }

    bool manual_updates_valid() const
    {
        if (!running)
            return true;
        const u32 active_frames=map_frame-visit_menu_frames;
        if (last_counts.values[0]-first_counts.values[0]!=active_frames)
            return false;
        for (u32 event=1; event<xr_session_observe_xbox::event_count; ++event)
            if (last_counts.values[event]-first_counts.values[event]<active_frames)
                return false;
        return true;
    }
#endif
    enum { settle_frames = 28, measure_frames = 48, readiness_limit = 360 };
    u32 route_step, route_age, measured;
    u64 dwellStart, dwellGameStart;
    bool dwellDone;
    IniDwellFrames iniDwellFrames;
    DwellSpikeTrace dwellSpikeTrace;
    script_ini_reuse::SessionStats iniDwellStart;
    bool reload_placed, anomaly_pending, anomaly_entered, camera_sweep, sweep_checked;
    Fvector sweep_start;
    u64 measured_ticks[measure_frames], last_tick, route_passes[18], route_dynamic[11];
    u32 minimum_free;
    u64 frame_phase_start[9], geometry_start[4], chunk_start[20], vertex_start[15];
    u64 worker_start[cordon_worker::Count];
    u64 cpu_start[cordon_cpu::Count];
    Fvector checkpoint;
    struct Target {
        u16 id;
        u64 stamp;
        Fvector position;
    } targets[24];
    u32 target_count;

    const CordonStop* current_stop() const {
        return route_step >= 3 ? cordonStops + route_step - 3 : NULL;
    }
    const char* route_name() const {
        if (route_step == 0) return "new_game";
        if (route_step == 1) return "village_before_save";
        if (route_step == 2) return camera_sweep ? "village_camera_sweep" : "village_after_load";
        return current_stop()->name;
    }
    static void teleport(CActor& actor, const Fvector& position, float heading) {
        Fmatrix transform = actor.XFORM();
        transform.c = position;
        actor.ForceTransform(transform);
        actor.cam_Active()->Set(heading,0.f,0.f);
    }
    CEntityAlive* select_model_target(CLevel& level, CActor& actor) {
        CEntityAlive* best = NULL;
        float bestDistance = 25.f;
        const CALifeObjectRegistry::OBJECT_REGISTRY& registry = ai().alife().objects().objects();
        for (CALifeObjectRegistry::OBJECT_REGISTRY::const_iterator it = registry.begin(); it != registry.end(); ++it) {
            const CSE_ALifeDynamicObject& server = *it->second;
            if (!server.m_bOnline || !dynamic_cast<const CSE_ALifeHumanStalker*>(&server)) continue;
            CEntityAlive* client = dynamic_cast<CEntityAlive*>(level.Objects.net_Find(server.ID));
            if (!client || client == &actor || !client->g_Alive() || !client->Visual()) continue;
            Fvector centre, direction;
            client->Center(centre);
            direction.sub(centre,Device.vCameraPosition);
            const float length = direction.magnitude();
            if (length < 2.f || length >= bestDistance) continue;
            direction.div(length);
            if (direction.dotproduct(Device.vCameraDirection)<.82f ||
                level.ObjectSpace.RayTest(Device.vCameraPosition,direction,length,collide::rqtStatic,NULL,&actor))
                continue;
            best = client;
            bestDistance = length;
        }
        return best;
    }
    bool model_view(CLevel& level, CActor& actor) {
        if (!modelProbePhase) {
            CEntityAlive* client = select_model_target(level,actor);
            if (!client) return route_age < 26;
            modelProbeTarget = client->ID();
            probeOrigin = actor.Position();
            probeAxis.sub(client->Position(),probeOrigin);
            probeAxis.y = 0;
            probeAxis.normalize();
            modelProbePhase = 1;
        }
        CEntityAlive* client = dynamic_cast<CEntityAlive*>(level.Objects.net_Find(modelProbeTarget));
        if (!client || !client->g_Alive()) {
            record("MODEL_VIEW_FAILURE reason=target_lost\n");
            teleport(actor,probeOrigin,.2f);
            modelProbePhase = 5;
            return false;
        }
        if (modelProbePhase == 1 || modelProbePhase == 3) {
            const float distance = modelProbePhase == 1 ? 5.5f : 16.f;
            Fvector position;
            position.mad(client->Position(),probeAxis,-distance);
            Fvector down;
            down.set(0.f,-1.f,0.f);
            Fvector rayOrigin = position;
            rayOrigin.y += 2.5f;
            collide::rq_result floor;
            if (level.ObjectSpace.RayPick(rayOrigin,down,4.f,collide::rqtStatic,floor,&actor))
                position.y = rayOrigin.y-floor.range+.06f;
            teleport(actor,position,atan2f(probeAxis.x,probeAxis.z));
            modelProbePresent = Device.dwFrame;
            ++modelProbePhase;
            return true;
        }
        Fvector centre, delta;
        client->Center(centre);
        delta.sub(centre,Device.vCameraPosition);
        const float horizontal = _sqrt(delta.x*delta.x+delta.z*delta.z);
        actor.cam_Active()->Set(atan2f(delta.x,delta.z),atan2f(delta.y,horizontal),0.f);
        if (Device.dwFrame-modelProbePresent < 4) return true;

        const float distance = delta.magnitude();
        delta.div(distance);
        const float facing = delta.dotproduct(Device.vCameraDirection);
        const bool visible = !level.ObjectSpace.RayTest(Device.vCameraPosition,delta,distance,collide::rqtStatic,NULL,&actor);
        const unsigned image = modelProbePhase == 2 ? 220u : 221u;
        const shared_str visual = client->cNameVisual();
        record("MODEL_VIEW_CAPTURE step=%u id=%u visual=%s distance=%.4f facing=%.4f unoccluded=%u\n",
            image, client->ID(), *visual ? *visual : "none", distance, facing, unsigned(visible));
        if (!capture(image)) captures_ok = false;
        ++modelProbePhase;
        if (modelProbePhase != 5) return true;
        teleport(actor,probeOrigin,.2f);
        return false;
    }
    void reset_route_window() {
        route_age = measured = target_count = 0;
        dwellStart = dwellGameStart = 0;
        dwellDone = false;
        last_tick = 0;
        minimum_free = u32(-1);
    }
    CCustomZone* route_zone(CLevel& level) const {
        return target_count ? dynamic_cast<CCustomZone*>(level.Objects.net_Find(targets[0].id)) : NULL;
    }
    u32 scan_route_targets(CLevel& level) {
        const CordonStop* stop = current_stop();
        target_count = 0;
        if (!stop) return 0;
        const size_t prefix = xr_strlen(stop->prefix);
        const bool zone_stop = route_step == 3 + _countof(cordonStops) - 1;
        const CALifeObjectRegistry::OBJECT_REGISTRY& registry = ai().alife().objects().objects();
        for (CALifeObjectRegistry::OBJECT_REGISTRY::const_iterator it = registry.begin(); it != registry.end(); ++it) {
            const CSE_ALifeDynamicObject& object = *it->second;
            if (!object.m_bOnline || !object.name_replace() || strncmp(object.name_replace(),stop->prefix,prefix)) continue;
            if (target_count == _countof(targets)) break;
            CObject* client = level.Objects.net_Find(object.ID);
            if (zone_stop) {
                CCustomZone* zone = dynamic_cast<CCustomZone*>(client);
                if (!zone || !zone->IsEnabled()) continue;
            } else {
                const bool correct_type = route_step == 5 ? dynamic_cast<const CSE_ALifeMonsterAbstract*>(&object) != NULL
                                                          : dynamic_cast<const CSE_ALifeHumanStalker*>(&object) != NULL;
                CEntityAlive* live = dynamic_cast<CEntityAlive*>(client);
                if (!correct_type || !live || !live->g_Alive()) continue;
            }
            Target& target = targets[target_count++];
            target.id = object.ID;
            target.stamp = object.m_switch_counter;
            target.position = client->Position();
        }
        return target_count;
    }
    u32 updated_route_targets(CLevel& level) const {
        u32 updated = 0;
        for (u32 i = 0; i != target_count; ++i) {
            const Target& target = targets[i];
            const CSE_ALifeDynamicObject* server = ai().alife().objects().object(target.id,true);
            CEntityAlive* client = dynamic_cast<CEntityAlive*>(level.Objects.net_Find(target.id));
            if (server && server->m_bOnline && client && client->g_Alive() &&
                (server->m_switch_counter != target.stamp || client->Position().distance_to_sqr(target.position) > .0025f))
                ++updated;
        }
        return updated;
    }
    bool finish_route_window(CLevel& level, CActor& actor, u64 measured_at) {
        const smart_zone_profile::Window* smartZone=smartZoneTrace ? xr_smart_zone_profile_end() : NULL;
        const scheduler_detail::Window& detail=scheduler_detail::endWindow();
        particle_cost::routeThread = 0;
        const RouteLogCosts log_costs=end_route_log_window();
        if (smartZone) {
            record("SMART_ZONE_WINDOW name=%s calls=%u ticks=%I64u worst=%I64u object=%u hooks=%u hook_ticks=%I64u skipped=%u invalid=%u overflow=%u\n",
                route_name(),smartZone->calls,smartZone->total,smartZone->worst,smartZone->worstObject,
                smartZone->events,smartZone->hookTicks,smartZone->skipped,smartZone->invalid,smartZone->overflow);
            for (u32 i=0;i<smartZone->count;++i) {
                const smart_zone_profile::Symbol& symbol=smartZone->symbols[i];
                if (symbol.total.calls)
                    record("SMART_ZONE_LUA name=%s line=%d calls=%u ticks=%I64u exclusive=%I64u max=%I64u peak_calls=%u peak=%I64u peak_exclusive=%I64u source=%s\n",
                        route_name(),symbol.line,symbol.total.calls,symbol.total.total,symbol.total.exclusive,symbol.total.max,
                        symbol.peak.calls,symbol.peak.total,symbol.peak.exclusive,symbol.source);
            }
        }
        static const char* plannerPhases[] = { "update", "check", "search", "transition", "execute" };
        static_assert(_countof(plannerPhases) == planner_cost::Count, "planner phase schema");
        for (u32 depth = 0; depth < planner_cost::LevelCount; ++depth) {
            const planner_cost::PlanCounts& counts = planner_cost::plans[depth];
            record("CORDON_PLAN_TOTAL name=%s level=%u cached=%u invalidated=%u failed=%u visited=%I64u balance=%u\n",
                route_name(), depth, counts.cached, counts.invalidated, counts.failed, counts.visited,
                planner_cost::brainDepth + planner_cost::updateDepth);
            for (u32 phase = 0; phase < _countof(plannerPhases); ++phase) {
                const particle_cost::Cost& cost = planner_cost::costs[depth][phase];
                record("CORDON_PLAN_COST name=%s level=%u phase=%s calls=%u ticks=%I64u max=%I64u hz=%I64u\n",
                    route_name(), depth, plannerPhases[phase], cost.calls, cost.ticks, cost.maxTicks, u64(frequency.QuadPart));
            }
        }
        static const char* stalkerPhases[] = { "Scheduled", "ObjectHandler", "Animation", "Agent", "Vision", "VisionDispatch", "Enemies", "Memory", "Inherited", "Scripts", "Think", "Touch", "Inventory", "Physics", "Brain", "Movement" };
        static_assert(_countof(stalkerPhases) == stalker_cost::Count, "stalker phase schema");
        for (u32 phase = 0; phase < _countof(stalkerPhases); ++phase) {
            const particle_cost::Cost& cost = stalker_cost::costs[phase];
            record("CORDON_STALKER name=%s phase=%s calls=%u ticks=%I64u max=%I64u hz=%I64u\n",
                route_name(), stalkerPhases[phase], cost.calls, cost.ticks, cost.maxTicks, u64(frequency.QuadPart));
        }
        static const char* particlePhases[] = {
            "scheduled", "lifetime", "simulation", "spatial", "effect",
            "actions", "animate", "collision", "bounds"
        };
        static_assert(_countof(particlePhases) == particle_cost::Count, "particle phase schema");
        for (u32 phase = 0; phase < _countof(particlePhases); ++phase) {
            const particle_cost::Cost& cost = particle_cost::costs[phase];
            record("CORDON_PARTICLES name=%s phase=%s calls=%u items=%I64u ticks=%I64u max=%I64u hz=%I64u depth=%u\n",
                route_name(), particlePhases[phase], cost.calls, cost.items, cost.ticks,
                cost.maxTicks, u64(frequency.QuadPart), particle_cost::simulationDepth);
        }
        u64 fusedActions[2];
        xr_get_color_size_counters(fusedActions);
        u64 particleColors[2];
        xr_get_particle_color_counters(particleColors);
        record("CORDON_COLOR_LIVE_WINDOW name=%s packed=%I64u stock=%I64u\n",route_name(),particleColors[0],particleColors[1]);
        record("CORDON_COLOR_SIZE_WINDOW name=%s pairs=%I64u particles=%I64u\n",route_name(),fusedActions[0],fusedActions[1]);
        if (particleActionCounts) {
            CordonParticleActions snapshot;
            xr_end_cordon_particle_actions(&snapshot);
            record("CORDON_ACTION_SAMPLE name=%s updates=%I64u sampled=%I64u pairs=%I64u pair_particles=%I64u invalid=%I64u\n",
                route_name(),snapshot.updates,snapshot.sampledUpdates,snapshot.colorSizePairs,snapshot.colorSizeParticles,snapshot.invalidTypes);
            record("CORDON_SPHERE_SAMPLE name=%s calls=%I64u particles=%I64u unequal=%I64u unequal_particles=%I64u\n",
                route_name(),snapshot.sphereCalls,snapshot.sphereParticles,snapshot.unequalSphereCalls,snapshot.unequalSphereParticles);
            for (unsigned type=0;type<CordonParticleActions::types;++type) {
                const CordonParticleActions::Action& action=snapshot.actions[type];
                if (action.calls) record("CORDON_ACTION_TYPE name=%s id=%u calls=%I64u particles=%I64u empty=%I64u ticks=%I64u\n",
                    route_name(),type,action.calls,action.particles,action.empty,action.ticks);
                for (unsigned next=0;next<CordonParticleActions::types;++next) {
                    const u32 pairs=snapshot.adjacent[type][next];
                    if (pairs) record("CORDON_ACTION_PAIR name=%s first=%u next=%u calls=%u\n",route_name(),type,next,pairs);
                }
            }
        }
        if (npc_lua_detail::profile || npc_lua_detail::trim) {
            const bool restored=npc_lua_detail::remove(ai().script_engine().lua());
            record("CORDON_NPC_LUA_OVERLAY name=%s mode=%s verified=%u restored=%u errors=%u balanced=%u\n",
                route_name(), npc_lua_detail::profile ? "profile" : "trim", npc_lua_detail::overlayVerified ? 1u : 0u,
                restored ? 1u : 0u, npc_lua_detail::errors, npc_lua_detail::active==npc_lua_detail::Count ? 1u : 0u);
        }
        if (npc_lua_detail::profile) {
            static const char* phases[]={"empty","prelude","light","state","trade","sound","tip","info"};
            static_assert(_countof(phases)==npc_lua_detail::Count,"NPC Lua phase schema");
            for (unsigned phase=0;phase<npc_lua_detail::Count;++phase) {
                const particle_cost::Cost& cost=npc_lua_detail::costs[phase];
                record("CORDON_NPC_LUA_PHASE name=%s phase=%s calls=%u ticks=%I64u max=%I64u hz=%I64d\n",
                    route_name(),phases[phase],cost.calls,cost.ticks,cost.maxTicks,frequency.QuadPart);
            }
        }
        if (npc_lua_detail::profile) {
            const npc_state_goap::Update& total=npc_state_goap::total;
            const npc_state_goap::Update& longest=npc_state_goap::longest;
            record("CORDON_STATE_GOAP name=%s calls=%u ticks=%I64u max=%I64u cached=%u failed=%u visited=%u longest_cached=%u longest_visited=%u depth=%u evaluating=%u hz=%I64u\n",
                route_name(),npc_state_goap::calls,total.elapsed,longest.elapsed,total.cached,total.failed,total.visited,
                longest.cached,longest.visited,npc_state_goap::depth,npc_state_goap::evaluating,u64(frequency.QuadPart));
            record("CORDON_GC_BUCKETS name=%s buckets=%u\n",route_name(),npc_state_gc::buckets);
            static const char* actionStages[]={"finalize","initialize"};
            for (unsigned i=0;i<npc_state_goap::ActionKinds;++i)
                record("CORDON_STATE_ACTION name=%s phase=%s calls=%u ticks=%I64u max=%I64u longest_id=%u longest_ticks=%I64u\n",
                    route_name(),actionStages[i],total.action[i].calls,total.action[i].ticks,total.action[i].max,
                    longest.actionId[i],longest.action[i].ticks);
            static const char* collector[]={"pause","propagate","sweepstring","sweep","finalize","atomic","full"};
            static_assert(_countof(collector)==npc_state_goap::CollectorKinds,"Collector trace schema");
            for (unsigned i=0;i<npc_state_goap::CollectorKinds;++i) {
                const npc_state_goap::Timing& window=npc_state_gc::window[i];
                const npc_state_goap::Timing& planner=total.collector[i];
                record("CORDON_STATE_GC name=%s kind=%s calls=%u ticks=%I64u max=%I64u planner_calls=%u planner_ticks=%I64u longest_calls=%u longest_ticks=%I64u\n",
                    route_name(),collector[i],window.calls,window.ticks,window.max,planner.calls,planner.ticks,
                    longest.collector[i].calls,longest.collector[i].ticks);
            }
            static const char* phases[]={"check","search","transition","execute","outside"};
            static_assert(_countof(phases)==npc_state_goap::Count,"State planner phase schema");
            for (unsigned i=0;i<npc_state_goap::Count;++i) {
                const npc_state_goap::Timing& part=total.phases[i];
                const npc_state_goap::Timing& eval=total.evaluator[i];
                record("CORDON_STATE_GOAP_PHASE name=%s phase=%s calls=%u ticks=%I64u max=%I64u eval_calls=%u eval_ticks=%I64u longest_ticks=%I64u longest_eval_calls=%u longest_eval_ticks=%I64u\n",
                    route_name(),phases[i],part.calls,part.ticks,part.max,eval.calls,eval.ticks,longest.phases[i].ticks,
                    longest.evaluator[i].calls,longest.evaluator[i].ticks);
            }
        }
        if (npc_base_cost::enabled) {
            static const char* phases[]={"base","entity","object","binder","condition_time","condition_update","fire","blood","wounds"};
            static_assert(_countof(phases)==npc_base_cost::Count,"NPC base profile schema");
            for (unsigned phase=0;phase<npc_base_cost::Count;++phase) {
                const particle_cost::Cost& cost=npc_base_cost::costs[phase];
                record("CORDON_NPC_BASE name=%s phase=%s calls=%u ticks=%I64u max=%I64u hz=%I64d depth=%u\n",
                    route_name(),phases[phase],cost.calls,cost.ticks,cost.maxTicks,frequency.QuadPart,npc_base_cost::depth);
            }
        }
        record("CORDON_SCHEDULER_DETAIL name=%s visited=%u rejected=%u stops=%u exceptions=%u\n",
            route_name(),detail.visited,detail.rejected,detail.budgetStops,detail.exceptions);
        static const char* detailNames[]={"needed","scale","update","name","events","prediction","map"};
        static_assert(_countof(detailNames)==scheduler_detail::Count,"scheduler profile schema");
        for (u32 phase=0;phase!=_countof(detailNames);++phase)
            record("CORDON_DETAIL name=%s phase=%s calls=%u ticks=%I64u\n",
                route_name(),detailNames[phase],detail.calls[phase],detail.ticks[phase]);
        for (u32 slot=0;slot!=_countof(detail.classes);++slot) {
            const scheduler_detail::ObjectClass& item=detail.classes[slot];
            if (item.calls)
                record("CORDON_SCHEDULED_CLASS name=%s vtable=%08x calls=%u ticks=%I64u max=%I64u\n",
                    route_name(),item.vtable,item.calls,item.ticks,item.longest);
        }
        record("CORDON_PERSIST_LOG name=%s lines=%u bytes=%u writes=%u spills=%u ticks=%I64u\n",
            route_name(),log_costs.lines,log_costs.bytes,log_costs.writes,log_costs.spills,log_costs.ticks);
        u64 elapsed = 0;
        u32 over100=0;
        for (u32 i=0; i!=measure_frames; ++i) {
            elapsed += measured_ticks[i];
            if (measured_ticks[i]>u64(frequency.QuadPart)/10) ++over100;
        }
        std::sort(measured_ticks,measured_ticks+measure_frames);
        last_counts = xr_session_observe_xbox::snapshot();
        u32 updates[xr_session_observe_xbox::event_count];
        bool progressed = true;
        for (u32 i = 0; i != xr_session_observe_xbox::event_count; ++i) {
            updates[i] = last_counts.values[i]-first_counts.values[i];
            progressed = progressed && updates[i] > 0;
        }
        u64 pass[18], dynamic[11];
        xr_r1_pass_totals(pass);
        xr_cordon_dynamic_profile(dynamic);
        const bool zone_stop = route_step == 3 + _countof(cordonStops) - 1;
        const u32 updated = zone_stop ? 0 : updated_route_targets(level);
        const CordonStop* destination = current_stop();
        Fvector expected;
        if (destination) expected.set(destination->x,destination->y,destination->z);
        const bool local = !destination || actor.Position().distance_to_sqr(expected) < 16.f;
        const bool active = !destination || (zone_stop ? route_zone(level) != NULL : updated > 0);
        const Fvector& view = Device.vCameraDirection;
        record("CORDON_ROUTE_METRIC name=%s intervals=%u ticks=%I64u hz=%I64d p50=%I64u p95=%I64u worst=%I64u min_free=%u over100=%u level=%u client=%u server=%u physics=%u targets=%u updated=%u local=%u pos=%.5f,%.5f,%.5f view=%.5f,%.5f,%.5f\n",
            route_name(), measure_frames, elapsed, frequency.QuadPart, measured_ticks[(measure_frames-1)/2],
            measured_ticks[(95*measure_frames+99)/100-1], measured_ticks[measure_frames-1], minimum_free, over100,
            updates[0], updates[1], updates[2], updates[3], target_count, updated, local?1u:0u,
            actor.Position().x, actor.Position().y, actor.Position().z, view.x, view.y, view.z);
        record("CORDON_ROUTE_R1 name=%s dynamic=%I64u query=%I64u sort=%I64u hud=%I64u actor_light=%I64u sector=%I64u occlusion=%I64u object_light=%I64u queue=%I64u glow_light=%I64u candidates=%I64u submissions=%I64u\n",
            route_name(), pass[4]-route_passes[4], dynamic[0]-route_dynamic[0], dynamic[1]-route_dynamic[1],
            dynamic[2]-route_dynamic[2], dynamic[3]-route_dynamic[3], dynamic[4]-route_dynamic[4],
            dynamic[5]-route_dynamic[5], dynamic[6]-route_dynamic[6], dynamic[7]-route_dynamic[7],
            dynamic[8]-route_dynamic[8], dynamic[9]-route_dynamic[9], dynamic[10]-route_dynamic[10]);
        u64 bind[6], vertex[15];
        xr_end_cordon_bind_sample(bind);
        preview_vertex_cost(vertex);
        record("CORDON_VERTEX_BIND name=%s draws=%I64u samples=%I64u changes=%I64u unbound=%I64u nonzero_offset=%I64u query_ticks=%I64u wait_ticks=%I64u lock_ticks=%I64u\n",
            route_name(),bind[0],bind[1],bind[2],bind[3],bind[4],bind[5],vertex[2]-vertex_start[2],vertex[3]-vertex_start[3]);
        u64 phases[9], geometry[4];
        xr_sample_frame_phases(measured_at,phases);
        geometry_io_sample(geometry);
        record("CORDON_ROUTE_COST name=%s outside=%I64u update=%I64u dispatch=%I64u begin=%I64u render=%I64u end=%I64u present=%I64u join=%I64u fallback=%I64u geometry_reads=%I64u geometry_bytes=%I64u geometry_ticks=%I64u\n",
            route_name(), phases[0]-frame_phase_start[0], phases[1]-frame_phase_start[1], phases[2]-frame_phase_start[2],
            phases[3]-frame_phase_start[3], phases[4]-frame_phase_start[4], phases[5]-frame_phase_start[5],
            phases[6]-frame_phase_start[6], phases[7]-frame_phase_start[7], phases[8]-frame_phase_start[8],
            geometry[0]-geometry_start[0], geometry[1]-geometry_start[1], geometry[2]-geometry_start[2]);
        u64 chunks[20];
        geometry_chunk_totals(chunks);
        record("CORDON_GEOMETRY_CHUNKS name=%s vertex_reads=%I64u vertex_seeks=%I64u vertex_bytes=%I64u vertex_ticks=%I64u index_reads=%I64u index_seeks=%I64u index_bytes=%I64u index_ticks=%I64u\n",
            route_name(),chunks[6]-chunk_start[6],chunks[7]-chunk_start[7],chunks[8]-chunk_start[8],chunks[9]-chunk_start[9],
            chunks[16]-chunk_start[16],chunks[17]-chunk_start[17],chunks[18]-chunk_start[18],chunks[19]-chunk_start[19]);
        record("CORDON_GEOMETRY_PLAN name=%s vertex_reads=%I64u vertex_seeks=%I64u vertex_bytes=%I64u index_reads=%I64u index_seeks=%I64u index_bytes=%I64u\n",
            route_name(),chunks[3]-chunk_start[3],chunks[4]-chunk_start[4],chunks[5]-chunk_start[5],
            chunks[13]-chunk_start[13],chunks[14]-chunk_start[14],chunks[15]-chunk_start[15]);
        static const char* fields[] = {
            "frames", "worker", "fallback", "invalid", "parallel_calls", "same_processor",
            "release_ticks", "yield_ticks", "worker_start_ticks", "parallel_ticks", "frame_mt_ticks", "join_ticks",
            "join_start_ticks", "join_parallel_ticks", "join_frame_mt_ticks", "join_handoff_ticks"
        };
        static_assert(_countof(fields) == cordon_worker::Count, "worker counter schema");
        u64 workers[cordon_worker::Count];
        xr_cordon_worker_sample(workers);
        record("CORDON_WORKER name=%s",route_name());
        for (u32 field=0; field!=_countof(fields); ++field) {
            workers[field]-=worker_start[field];
            record(" %s=%I64u",fields[field],workers[field]);
        }
        record("\n");
        static const char* cpu_fields[] = {
            "level_calls", "level_ticks", "setup_ticks", "receive_ticks", "events_ticks", "objects_ticks",
            "script_ticks", "commanders_ticks", "level_tail_ticks",
            "scheduler_calls", "scheduler_ticks", "scheduler_bookkeeping_ticks", "scheduler_realtime_ticks",
            "scheduler_normal_ticks", "net_calls", "net_ticks", "net_other_ticks", "client_send_ticks",
            "server_update_ticks", "lua_gc_calls", "lua_gc_ticks"
        };
        static_assert(_countof(cpu_fields)==cordon_cpu::Count,"CPU profile schema");
        u64 cpu[cordon_cpu::Count];
        xr_cordon_cpu_profile_sample(cpu);
        record("CORDON_CPU name=%s",route_name());
        for (u32 field=0;field!=_countof(cpu_fields);++field)
            record(" %s=%I64u",cpu_fields[field],cpu[field]-cpu_start[field]);
        record("\n");
        const bool worker_ok=workers[cordon_worker::Frames]==measure_frames && !workers[cordon_worker::InvalidStamps];
        const bool pass_window = worker_ok && elapsed && minimum_free != u32(-1) && progressed && local && active;
        if (!pass_window) record("CORDON_ROUTE_FAILURE name=%s progressed=%u local=%u active=%u\n",route_name(),progressed,local,active);
        return pass_window;
    }

    bool wait_for_scheduler_sample(u64 now)
    {
        const u64 world = ai().alife().time_manager().game_time();
        if (!dwellStart) {
            dwellStart = now;
            dwellGameStart = world;
            if (iniSessionMode) {
                iniDwellFrames.start(now);
                if (traceDwellSpikes) dwellSpikeTrace.begin(now);
                iniDwellStart=xr_script_ini_session_stats();
                return true;
            }
            scheduler_detail::beginWindow();
            scheduler_dwell::begin(frequency.QuadPart);
            if (smartZonePhases) xr_smart_zone_phases_begin(u64(frequency.QuadPart)/50);
            if (smartZoneInner) xr_smart_zone_inner_begin("esc_blokpost",u64(frequency.QuadPart)/50,smartZoneCollector,smartZoneFunctions,smartZoneIni);
            if (smartZoneFunctions) xr_smart_zone_profile_begin();
            return true;
        }
        const u64 elapsed = now-dwellStart;
        if (iniSessionMode) iniDwellFrames.add(now,frequency.QuadPart);
        if (traceDwellSpikes) dwellSpikeTrace.add(now,frequency.QuadPart);
        const u64 gameElapsed = world>=dwellGameStart ? world-dwellGameStart : 0;
        if (elapsed<u64(frequency.QuadPart)*45 &&
            (elapsed<u64(frequency.QuadPart)*8 || gameElapsed<360000))
            return true;

        if (iniSessionMode) {
            const script_ini_reuse::SessionStats s=xr_script_ini_session_stats();
            const IniDwellFrames& frame=iniDwellFrames;
            record("CORDON_INI_DWELL name=%s intervals=%u elapsed=%I64u world_ms=%I64u hz=%I64d p50_bin=%u p95_bin=%u p99_bin=%u worst=%I64u over33=%u over67=%u over100=%u min_free=%u requests=%u reads=%u hits=%u ini_ticks=%I64u\n",
                route_name(),frame.intervals,frame.total,gameElapsed,frequency.QuadPart,frame.quantile(50),frame.quantile(95),
                frame.quantile(99),frame.worst,frame.above33,frame.above67,frame.above100,frame.minimumFree,
                s.requests-iniDwellStart.requests,s.reads-iniDwellStart.reads,s.hits-iniDwellStart.hits,s.ticks-iniDwellStart.ticks);
            if (traceDwellSpikes) dwellSpikeTrace.end(route_name());
            for (unsigned i=0;i<IniDwellFrames::Bins;++i)
                if (frame.bins[i]) record("CORDON_INI_FRAME_BIN name=%s bin=%u count=%u\n",route_name(),i,frame.bins[i]);
            dwellDone=true;
            return false;
        }
        const scheduler_detail::Window& schedule = scheduler_detail::endWindow();
        const scheduler_dwell::Window& sample = scheduler_dwell::end();
        record("CORDON_DWELL name=%s elapsed=%I64u hz=%I64d world_ms=%I64u events=%u dropped=%u updates=%u exceptions=%u\n",
            route_name(),elapsed,frequency.QuadPart,gameElapsed,sample.count,sample.dropped,
            schedule.calls[scheduler_detail::Update],schedule.exceptions);
        for (u32 slot=0;slot!=_countof(schedule.classes);++slot) {
            const scheduler_detail::ObjectClass& item = schedule.classes[slot];
            if (item.calls)
                record("CORDON_DWELL_CLASS name=%s vtable=%08x calls=%u ticks=%I64u max=%I64u\n",
                    route_name(),item.vtable,item.calls,item.ticks,item.longest);
        }
        for (unsigned idx=0;idx<sample.count;++idx) {
            const scheduler_dwell::Event& event = sample.events[idx];
            record("CORDON_DWELL_EVENT name=%s vtable=%08x id=%u frame=%u interval_ms=%u ticks=%I64u\n",
                route_name(),event.vtable,event.id,event.frame,event.updateDelta,event.ticks);
        }
        if (smartZonePhases) {
            const smart_zone_phases::Window& phases = *xr_smart_zone_phases_end();
            record("SMART_ZONE_PHASES name=%s calls=%u callbacks=%u invalid=%u slow=%u dropped=%u\n",
                route_name(),phases.calls,phases.callbacks,phases.invalid,phases.count,phases.dropped);
            for (u32 i=0;i<=phases.count;++i) {
                const smart_zone_phases::Event& event = i ? phases.slow[i-1] : phases.peak;
                record("SMART_ZONE_PHASE_EVENT name=%s peak=%u id=%u frame=%u interval_ms=%u entered=%u ticks=%I64u before=%I64u callback=%I64u after=%I64u object=%s\n",
                    route_name(),i ? 0u : 1u,event.id,event.frame,event.interval,event.entered,
                    event.elapsed,event.before,event.callback,event.after,event.name);
            }
        }
        if (smartZoneInner) {
            const smart_zone_inner::Window& inner = *xr_smart_zone_inner_end();
            record("SMART_ZONE_INNER name=%s calls=%u invalid=%u slow=%u dropped=%u\n",
                route_name(),inner.calls,inner.invalid,inner.count,inner.dropped);
            if (inner.calls) for (u32 i=0;i<=inner.count;++i) {
                const smart_zone_inner::Sample& row = i ? inner.slow[i-1] : inner.peak;
                record("SMART_ZONE_INNER_EVENT name=%s peak=%u id=%u frame=%u ticks=%I64u callback=%I64u interval_ms=%u outside_lua=%u\n",
                    route_name(),i ? 0u : 1u,row.id,row.frame,row.elapsed,row.callback,row.interval,row.outsideLua);
                static const char* names[]={"lua_pcall","transfer","send","load","apply"};
                static_assert(_countof(names)==smart_zone_inner::Count,"smart-zone scope schema");
                for (unsigned phase=0;phase<smart_zone_inner::Count;++phase) {
                    const smart_zone_inner::Usage& usage = row.phases[phase];
                    record("SMART_ZONE_INNER_TIME name=%s peak=%u id=%u frame=%u phase=%s calls=%u ticks=%I64u\n",
                        route_name(),i ? 0u : 1u,row.id,row.frame,names[phase],usage.calls,usage.elapsed);
                }
                const script_ini_reuse::Stats& ini = row.ini;
                record("SMART_ZONE_INI name=%s peak=%u id=%u frame=%u requests=%u reads=%u hits=%u eligible=%u rejected=%u bytes=%u ticks=%I64u read=%I64u copy=%I64u\n",
                    route_name(),i ? 0u : 1u,row.id,row.frame,ini.requests,ini.reads,ini.copies,ini.eligible,ini.rejected,
                    ini.bytes,ini.ticks,ini.readTicks,ini.copyTicks);
                if (smartZoneCollector) {
                    static_assert(unsigned(smart_zone_inner::CollectorKinds)==unsigned(npc_state_goap::CollectorKinds),"collector trace schema");
                    record("SMART_ZONE_GC_BUCKETS name=%s peak=%u id=%u frame=%u count=%u\n",
                        route_name(),i ? 0u : 1u,row.id,row.frame,row.buckets);
                    for (unsigned phase=0;phase<smart_zone_inner::CollectorKinds;++phase) {
                        const smart_zone_inner::Usage& usage = row.collector[phase];
                        record("SMART_ZONE_GC name=%s peak=%u id=%u frame=%u phase=%u calls=%u ticks=%I64u\n",
                            route_name(),i ? 0u : 1u,row.id,row.frame,phase,usage.calls,usage.elapsed);
                    }
                }
            }
        }
        if (smartZoneFunctions) {
            const smart_zone_profile::Window& lua = *xr_smart_zone_profile_end();
            record("SMART_ZONE_FUNCTIONS name=%s calls=%u skipped=%u invalid=%u overflow=%u id=%u frame=%u ticks=%I64u\n",
                route_name(),lua.calls,lua.skipped,lua.invalid,lua.overflow,lua.worstObject,lua.worstFrame,lua.worst);
            for (unsigned i=0;i<lua.count;++i) {
                const smart_zone_profile::Symbol& symbol = lua.symbols[i];
                if (!symbol.peak.calls) continue;
                record("SMART_ZONE_FUNCTION name=%s line=%d calls=%u ticks=%I64u exclusive=%I64u source=%s\n",
                    route_name(),symbol.line,symbol.peak.calls,symbol.peak.total,symbol.peak.exclusive,symbol.source);
            }
        }
        dwellDone = true;
        return false;
    }
    #include "../runtime/spatial/spatial_frame_profile.inc"
    #include "../runtime/spatial/spatial_walk_benchmark.inc"
    #include "../runtime/session/fog_benchmark.inc"
    #include "../runtime/session/fog-round-trip.inc"
    #include "../runtime/render/cell-probe.inc"
    #include "../runtime/session/village-profile.inc"
    #include "../runtime/session/gameplay-route.inc"

    virtual void OnFrame() {
        if (!gameplay_memory_probe)
            sample_asset_peak(gameplay_atp_profile && map_frame && atp_phase && atp_phase!=3 ? "bandit_atp" : route_name());
        ++frames;
        if (quit_queued) return;
        CLevel* level = g_pGameLevel ? dynamic_cast<CLevel*>(g_pGameLevel) : NULL;
        CActor* actor = level ? dynamic_cast<CActor*>(level->CurrentEntity()) : NULL;
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        if (!cell_manual && !gameplay_manual && double(now.QuadPart-started.QuadPart)/frequency.QuadPart > 1200.) {
            record("CORDON_ROUTE_FAILURE name=%s reason=deadline\n",route_name());
            valid_frames = false;
            stop(actor);
            return;
        }
        if (menuSteps < 4 && !level && MainMenu()) {
            if (!MainMenu()->IsActive()) return;
            if (!menuSteps) {
                if (!benchmark.apply()) {
                    record("CORDON_ROUTE_FAILURE name=new_game reason=benchmark_profile\n");
                    valid_frames=false;
                    stop(actor);
                    return;
                }
                if (gameplay_manual && !gameplay_pistol_probe && !gameplay_menu_probe && !gameplay_atp_profile) {
                    if (MainMenu()->IsActive()) {
                        menuSteps=4;
                        check(!Engine.Event.Peek("KERNEL:start"),"original_menu_waits_for_player",cycle);
                        stage("cordon_manual_waiting_at_menu",cycle);
                        saved_menu.menu_frame=frames;
                    }
                } else if (fog_no_alife) {
                    Console->Execute(npp_round_trip ? "start server(l12_stancia_2/single) client(localhost)" :
                        "start server(l01_escape/single) client(localhost)");
                    menuSteps = 4;
                    const bool queued = !!Engine.Event.Peek("KERNEL:start");
                    check(queued,"preview_queued_cordon",cycle);
                    if (!queued) stop(actor);
                } else if (gameplay_atp_profile || gameplay_npc_stress) {
                    Console->Execute(gameplay_atp_auto || gameplay_npc_stress
                        ? "start server(cordon_atp_reference/single/alife/load) client(localhost)"
                        : "start server(village/single/alife/load) client(localhost)");
                    menuSteps=4;
                    const bool queued=!!Engine.Event.Peek("KERNEL:start");
                    check(queued,"original_menu_queued_village_save",cycle);
                    if (!queued) stop(actor);
                } else if (MainMenu()->IsActive()) menuSteps = 1;
            } else if (MainMenu()->IsActive() && !(frames%30)) {
                const int key = menuSteps == 2 ? DIK_DOWN : DIK_RETURN;
                MainMenu()->IR_OnKeyboardPress(key);
                MainMenu()->IR_OnKeyboardRelease(key);
                if (++menuSteps == 4) {
                    const bool started_game = !!Engine.Event.Peek("KERNEL:start");
                    check(started_game,"original_menu_queued_new_game",cycle);
                    if (!started_game) stop(actor);
                }
            }
            return;
        }
        if (level && gameplay_manual) saved_menu.saw_level=true;
        if ((gameplay_saved_menu_probe || gameplay_menu_idle_probe) && !level) { saved_menu_start(frames); return; }
        if (gameplay_auto || gameplay_manual || gameplay_atp_auto || gameplay_npc_stress) { gameplay_frame(level,actor,now); return; }
        if (cell_resource_profile) { village_profile_frame(level,actor,now.QuadPart); return; }
        if (cell_pack) { cell_frame_step(level,actor); return; }
        if (strstr(Core.Params, "-r1_fog_benchmark")) {
            if (fog_round_trip)
                fog_round_trip_frame(level, actor, now.QuadPart);
            else
                fog_benchmark_frame(level, actor, now.QuadPart);
            return;
        }
        if (actor && !actor->g_Alive()) {
            record("CORDON_ROUTE_FAILURE name=%s reason=actor_died\n",route_name());
            valid_frames=false;
            stop(actor);
            return;
        }
        if (!valid_actor(level,actor) || Device.dwPrecacheFrame || !ai().get_alife()) return;
        if (!GodMode()) psActorFlags.set(AF_GODMODE,TRUE);
        if (!GodMode()) {
            record("CORDON_ROUTE_FAILURE name=%s reason=actor_protection_inactive\n",route_name());
            valid_frames=false;
            stop(actor);
            return;
        }
        if (!running || (route_step==2 && !reload_placed)) record("CORDON_ROUTE_GOD name=%s enabled=1\n",route_name());
        if (!*level->name() || xr_strcmp(*level->name(),"l01_escape")) return;
        running = level_actor_ready = player_ready = true;
        if (route_step == 2 && !reload_placed) {
            if (!InterlockedCompareExchange(&cordon_restore_done,0,0)) return;
            const float distance = actor->Position().distance_to(checkpoint);
            record("CORDON_ROUTE_RESTORED distance=%.6f x=%.5f y=%.5f z=%.5f\n",distance,
                actor->Position().x, actor->Position().y, actor->Position().z);
            if (distance > .25f) { valid_frames = false; stop(actor); return; }
            actor->cam_Active()->Set(.2f,0.f,0.f);
            reload_placed = true;
            stage("cordon_route_restored",cycle);
        }
        if (anomaly_entered) {
            CCustomZone* zone = route_zone(*level);
            if (zone && zone->IsEnabled() && zone->ZoneState() != CCustomZone::eZoneStateIdle) {
                record("CORDON_ROUTE_ANOMALY state=%u actor_alive=1\n",unsigned(zone->ZoneState()));
                teleport(*actor,checkpoint,.2f);
                ++finished_visits;
                stop(actor);
            } else if (++route_age > 30) {
                record("CORDON_ROUTE_FAILURE name=anomalies reason=no_zone_transition\n");
                valid_frames = false;
                stop(actor);
            }
            return;
        }
        if (anomaly_pending) {
            CCustomZone* zone = route_zone(*level);
            if (zone && zone->ZoneState() == CCustomZone::eZoneStateIdle) {
                record("CORDON_ROUTE_ANOMALY_BEFORE state=%u\n",unsigned(zone->ZoneState()));
                teleport(*actor,zone->Position(),current_stop()->heading);
                anomaly_entered = true;
                route_age = 0;
            } else if (++route_age > 180) {
                record("CORDON_ROUTE_FAILURE name=anomalies reason=zone_never_idle\n");
                valid_frames = false;
                stop(actor);
            }
            return;
        }
        ++route_age;
        if (modelViews && (route_step == 1 || route_step == 3) && route_age <= 2 && Device.dwFrame>teleportPresent) {
            const unsigned step = (route_step == 1 ? 199u : 209u)+route_age;
            record("MODEL_TELEPORT_CAPTURE step=%u frames_since=%u\n",step,Device.dwFrame-teleportPresent);
            if (!capture(step)) captures_ok=false;
        }
        if (modelViews && route_step == 1 && route_age >= 9 && modelProbePhase < 5) {
            if (model_view(*level,*actor)) return;
            if (modelProbePhase == 5) route_age = 2;
        }
        if (route_age < settle_frames) return;
        if (schedulerDwell && (route_step==3 || route_step==4) && !dwellDone) {
            if (wait_for_scheduler_sample(now.QuadPart)) return;
            route_age = settle_frames;
        }
        if (!last_tick) {
            if (current_stop() && !scan_route_targets(*level)) {
                if (route_age > readiness_limit) {
                    record("CORDON_ROUTE_FAILURE name=%s reason=no_online_targets\n",route_name());
                    valid_frames = false;
                    stop(actor);
                }
                return;
            }
            first_counts = xr_session_observe_xbox::snapshot();
            xr_r1_pass_totals(route_passes);
            xr_cordon_dynamic_profile(route_dynamic);
            start_route_log_window();
            scheduler_detail::beginWindow();
            if (smartZoneTrace) xr_smart_zone_profile_begin();
            ZeroMemory(particle_cost::costs, sizeof(particle_cost::costs));
            ZeroMemory(stalker_cost::costs, sizeof(stalker_cost::costs));
            ZeroMemory(npc_base_cost::costs, sizeof(npc_base_cost::costs));
            ZeroMemory(&npc_state_goap::total,sizeof(npc_state_goap::total));
            ZeroMemory(&npc_state_goap::longest,sizeof(npc_state_goap::longest));
            npc_state_goap::calls=0;
            ZeroMemory(npc_state_gc::window,sizeof(npc_state_gc::window));
            npc_state_gc::buckets=0;
            ZeroMemory(planner_cost::costs, sizeof(planner_cost::costs));
            ZeroMemory(planner_cost::plans, sizeof(planner_cost::plans));
            particle_cost::routeThread = GetCurrentThreadId();
            if (npc_lua_detail::profile || npc_lua_detail::trim)
                npc_lua_detail::begin(ai().script_engine().lua());
            const u32 traceWindow = route_step + (route_step>=3 || camera_sweep ? 1u : 0u);
            geometryFrame=traceWindow*64;
            QueryPerformanceCounter(&now);
            last_tick = now.QuadPart;
            if (camera_sweep) sweep_start=Device.vCameraDirection;
            xr_sample_frame_phases(last_tick,frame_phase_start);
            geometry_io_sample(geometry_start);
            preview_vertex_cost(vertex_start);
            xr_begin_cordon_bind_sample(bindProfile);
            xr_begin_cordon_particle_actions(particleActionCounts);
            xr_reset_color_size_counters();
            xr_reset_particle_color_counters();
            geometry_chunk_totals(chunk_start);
            xr_cordon_worker_sample(worker_start);
            xr_cordon_cpu_profile_sample(cpu_start);
            return;
        }
        const u64 elapsed = now.QuadPart-last_tick;
        last_tick = now.QuadPart;
        if (!elapsed) return;
        MEMORYSTATUS memory = {sizeof(memory)};
        GlobalMemoryStatus(&memory);
        if (memory.dwAvailPhys < minimum_free) minimum_free = memory.dwAvailPhys;
        measured_ticks[measured++] = elapsed;
        if (camera_sweep) {
            if (measured==measure_frames/2) {
                const float mid_dot=sweep_start.dotproduct(Device.vCameraDirection);
                sweep_checked=mid_dot<-.75f;
                record("CORDON_ROUTE_SWEEP mid_dot=%.6f verified=%u\n",mid_dot,sweep_checked?1u:0u);
            }
            actor->cam_Active()->Set(.2f+float(2.f*PI)*float(measured)/measure_frames,0.f,0.f);
        }
        ++completed;
        if (measured != measure_frames) {
            ++geometryFrame;
            return;
        }
        geometryFrame=0xffffffffu;
        if (!finish_route_window(*level,*actor,now.QuadPart) || (camera_sweep && !sweep_checked)) { valid_frames = false; stop(actor); return; }
        char stage_name[64];
        sprintf_s(stage_name,"cordon_measured_%s",route_name());
        stage(stage_name,cycle);
        if (!capture(camera_sweep ? 107 : 100+route_step)) { captures_ok = valid_frames = false; stop(actor); return; }
        ++capture_count;
        if (route_step == 3 + _countof(cordonStops) - 1) {
            anomaly_pending = true;
            route_age = 0;
            return;
        }
        ++finished_visits;
        if (route_step==2 && !camera_sweep) {
            camera_sweep=true;
            reset_route_window();
            return;
        }
        camera_sweep=false;
        ++route_step;
        reset_route_window();
        if (route_step == 1) {
            Fvector village;
            village.set(-208.864456f,-20.168003f,-143.759323f);
            teleport(*actor,village,.2f);
            teleportPresent=Device.dwFrame;
        } else if (route_step == 2) {
            checkpoint = actor->Position();
            Console->Execute("save cordon_route");
            stage("cordon_route_save_requested",cycle);
            Console->Execute("load cordon_route");
            stage("cordon_route_load_requested",cycle);
        } else {
            const CordonStop& destination = *current_stop();
            Fvector position;
            position.set(destination.x,destination.y,destination.z);
            teleport(*actor,position,destination.heading);
            teleportPresent=Device.dwFrame;
        }
    }
};
}

extern "C" void geometry_load_sample(const char* phase,unsigned vbBytes,unsigned ibBytes)
{
    MEMORYSTATUS mem;mem.dwLength=sizeof(mem);GlobalMemoryStatus(&mem);
    char row[192];
    int len=sprintf_s(row,"GEOMETRY_AB visit=%u full=%u phase=%s available=%u vb=%u ib=%u\n",
        visitIndex,compare_full_geometry()?1u:0u,phase,mem.dwAvailPhys,vbBytes,ibBytes);
    DWORD written=0;
    if(len<=0 || !WriteFile(journal,row,len,&written,NULL) || written!=DWORD(len) || !FlushFileBuffers(journal))
        stage_error=true;
    if(len>0)record("%s",row);
}

int main()
{
    journal=CreateFileA("game:\\session_preview_cycle_stages.txt",GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(journal==INVALID_HANDLE_VALUE)return 20;
    LARGE_INTEGER frequency;frequency.QuadPart=0;if(!QueryPerformanceFrequency(&frequency) || frequency.QuadPart<=0){CloseHandle(journal);return 21;}
    cell_pack = true;
    cell_manual = cell_pack && fog_flag("game:\\cordon_cell_manual.flag");
    cell_profile_fog = cell_pack;
    cell_fade_probe = cell_pack && fog_flag("game:\\cordon_cell_fade_probe.flag");
    cell_resource_profile = cell_pack;
    gameplay_auto = false;
    gameplay_manual = true;
    record("XBOX_PLAYER_DEFAULTS version=1\n");
    gameplay_pistol_probe = false;
    gameplay_menu_probe = false;
    gameplay_memory_probe = false; // This executable always runs the stationary page experiment.
    gameplay_motion_residency = gameplay_memory_probe && fog_flag("game:\\cordon_motion_residency.flag");
    gameplay_route_frame_cost=gameplay_memory_probe && fog_flag("game:\\cordon_route_frame_cost.flag");
    gameplay_route_arenas=gameplay_memory_probe && fog_flag("game:\\cordon_route_arenas.flag");
    gameplay_route_scheduler=gameplay_route_frame_cost && fog_flag("game:\\cordon_route_scheduler.flag");
    xr_cordon_update_timing=gameplay_memory_probe && fog_flag("game:\\cordon_route_update_timing.flag");
    gameplay_route_r1_cost=gameplay_route_frame_cost && fog_flag("game:\\cordon_route_r1_cost.flag");
    gameplay_route_trim_game=gameplay_memory_probe && fog_flag("game:\\cordon_route_trim_game.flag");
    xr_packed_motion_measure=gameplay_motion_residency;
    xr_packed_motion_enabled=true;
    xr_packed_motion_verify=xr_packed_motion_enabled && gameplay_motion_residency && fog_flag("game:\\cordon_packed_rotation_verify.flag");
    gameplay_motion_reclaim = gameplay_motion_residency && fog_flag("game:\\cordon_motion_reclaim.flag");
    gameplay_saved_menu_probe = false;
    pda_pages::thread=GetCurrentThreadId();
    gameplay_menu_idle_probe = false;
    gameplay_atp_auto = false;
    gameplay_npc_stress = false;
    gameplay_atp_profile = false;
    const unsigned game_modes=unsigned(gameplay_auto)+unsigned(gameplay_manual)+unsigned(gameplay_atp_auto)+unsigned(gameplay_npc_stress);
    xr_shared_key_batches=true;
    record("CORDON_SHARED_KEY_BATCHES enabled=%u\n",xr_shared_key_batches);
    if (game_modes>1 ||
        (game_modes && (!cell_resource_profile || cell_manual ||
            fog_flag("game:\\cordon_fog_no_alife.flag") ||
            fog_flag("game:\\cordon_cell_fixed_eye.flag") ||
            fog_flag("game:\\cordon_cell_world_time_profile.flag")))) {
        record("CORDON_GAMEPLAY_CONFIG_ERROR\n");
        write_trace();
        CloseHandle(journal);
        return 24;
    }
    const bool story_info = true;
    const bool story_verify = story_info && fog_flag("game:\\cordon_alife_story_info_verify.flag");
    const bool story_pinned = story_info && fog_flag("game:\\cordon_alife_story_keys.flag");
    xr_cordon_story_info_options(story_info,story_verify);
    xr_cordon_story_info_pin_keys(story_pinned);
    const bool slice_schedule = true;
    xr_alife_slice_enable(slice_schedule);
    const bool deferred_tick = slice_schedule;
    const bool wide_queue = deferred_tick && fog_flag("game:\\cordon_alife_wide_tick_queue.flag");
    const bool stress_budget = slice_schedule && fog_flag("game:\\cordon_alife_slice_2ms.flag");
    xr_alife_deferred_tick_enable(deferred_tick,wide_queue);
    const bool catch_up = wide_queue && fog_flag("game:\\cordon_alife_catchup.flag");
    xr_alife_catchup_enable(catch_up);
    record("XCEL_ALIFE_CATCHUP active=%u\n",unsigned(catch_up));
    if (stress_budget) xr_alife_slice_limit(2);
    record("XCEL_ALIFE_DEFERRED_QUEUE depth=%u\n",deferred_tick ? (wide_queue ? 3u : 1u) : 0u);
    record("XCEL_ALIFE_DEFERRED_TICK active=%u\n",unsigned(deferred_tick));
    const bool slice_respawn = slice_schedule;
    xr_alife_respawn_continuation_enable(slice_respawn);
    record("XCEL_RESPAWN_CONTINUATION active=%u\n",unsigned(slice_respawn));
    record("XCEL_ALIFE_SLICES active=%u budget_ms=%u\n",unsigned(slice_schedule),slice_schedule ? (stress_budget ? 2u : 8u) : 0u);
    record("XCEL_STORY_KEYS active=%u\n", unsigned(story_pinned));
    record("XCEL_STORY_INFO active=%u verify=%u\n",unsigned(story_info),unsigned(story_verify));
    const bool info_text = true;
    const bool info_verify = info_text && fog_flag("game:\\cordon_alife_info_text_verify.flag");
    xr_alife_info_text_options(info_text,info_verify);
    record("XCEL_ALIFE_INFO_TEXT active=%u verify=%u\n",unsigned(info_text),unsigned(info_verify));
    const bool trace_gate = true;
    xr_alife_gate_inactive_respawn_trace(trace_gate);
    record("XCEL_ALIFE_TRACE_GATE active=%u\n",unsigned(trace_gate));
    const bool reuse_hom = true;
    xr_r1_hom_select(reuse_hom);
    const unsigned static_hom_mode = fog_flag("game:\\cordon_static_hom_reuse.flag") ? 2 :
        (fog_flag("game:\\cordon_static_hom_control.flag") ? 1 : 0);
    xr_r1_static_hom_select(static_hom_mode);
    record("CORDON_STATIC_HOM mode=%u\n",static_hom_mode);
    const bool sample_fences = fog_flag("game:\\cordon_r1_fence_probe.flag");
    xr_bind_spike_config(sample_fences);
    record("XCEL_R1_BIND_FENCE sample=%u\n",unsigned(sample_fences));
    record("XCEL_R1_HOM reuse=%u\n",unsigned(reuse_hom));
    if (cell_resource_profile && fog_flag("game:\\cordon_cell_world_time_profile.flag") &&
        !CopyFileA("game:\\data\\bootstrap.initial.ltx","game:\\data\\bootstrap.ltx",FALSE)) {
        record("XCEL_VILLAGE_FAILURE reason=restore_bootstrap error=%u\n",unsigned(GetLastError()));
        write_trace();
        CloseHandle(journal);
        return 27;
    }
    fog_no_alife = (cell_pack && !cell_resource_profile) || fog_flag("game:\\cordon_fog_no_alife.flag");
    fog_round_trip = fog_flag("game:\\cordon_fog_round_trip.flag");
    npp_round_trip = fog_round_trip && fog_flag("game:\\cell_streaming_npp2.flag");
    prepared_dry_weather = fog_round_trip && fog_flag("game:\\cordon_prepared_dry_weather.flag");
    const bool fog60 = fog_flag("game:\\cordon_fog_60.flag");
    const bool fog75 = fog_flag("game:\\cordon_fog_75.flag");
    const bool fog20 = fog_flag("game:\\cordon_fog_20.flag");
    if (unsigned(fog20) + unsigned(fog60) + unsigned(fog75) > 1) {
        CloseHandle(journal);
        return 26;
    }
    fog_percent = fog20 ? 20 : fog60 ? 60 : fog75 ? 75 : 100;
    const bool resident_geometry = fog_flag("game:\\cordon_geometry_resident.flag");
    const bool warm = fog_flag("game:\\cordon_spatial_warm.flag");
    const bool configured_spatial = fog_flag("game:\\cordon_spatial_config.flag");
    if (fog_round_trip && (!fog_no_alife || !configured_spatial)) {
        record("CORDON_RT_FAILURE seq=0 reason=requires_config_no_alife\n");
        write_trace();
        CloseHandle(journal);
        return 26;
    }
    record("CORDON_RT_MODE active=%u\n", unsigned(fog_round_trip));
    if (resident_geometry && (!fog_no_alife || fog_percent != 100 || warm)) {
        record("FOG_ROUTE_FAILURE reason=resident_profile\n");
        CloseHandle(journal);
        return 26;
    }
    sprintf_s(Core.Params, sizeof(Core.Params),
        "-r1 -ltx bootstrap.ltx -noprefetch -session_xml_startup_trace -r1_fog_benchmark %s %s",
        fog_no_alife ? "-level_preview" : "-session_alife_new",
        fog20 ? "-r1_display_fog_20" : fog60 ? "-r1_display_fog_60" : fog75 ? "-r1_display_fog_75" : "");
    if (gameplay_manual) strcat_s(Core.Params," -session_gamepad_layout");
    if (fog_flag("game:\\xbox_skip_intro.flag")) {
        strcat_s(Core.Params," -nointro");
        stage("xbox_test_intro_skipped",0);
    }
    if (gameplay_saved_menu_probe && fog_flag("game:\\cordon_gameplay_save_literal_probe.flag"))
        strcat_s(Core.Params," -xbox_save_literal_probe");
    if (gameplay_saved_menu_probe && fog_flag("game:\\cordon_gameplay_pda_full_probe.flag"))
        strcat_s(Core.Params," -xbox_pda_full_probe");
    {
        strcat_s(Core.Params," -xbox_pda_pressure_maps");
        if (gameplay_memory_probe && fog_flag("game:\\cordon_pda_test_pressure.flag"))
            strcat_s(Core.Params," -xbox_pda_test_pressure");
    }
    if (resident_geometry) strcat_s(Core.Params, sizeof(Core.Params), " -r1_geometry_resident");
    else if (warm) strcat_s(Core.Params, sizeof(Core.Params), " -r1_spatial_catalog");
    if (configured_spatial) strcat_s(Core.Params, sizeof(Core.Params), " -r1_spatial_config");
    record("FOG_CONFIG_BENCH active=%u\n", unsigned(configured_spatial));
    const bool shadow_budget = warm && fog_percent == 20 && fog_flag("game:\\cordon_spatial_shadow_budget.flag");
    xr_spatial_shadow_limit(shadow_budget);
    record("CORDON_SPATIAL_SHADOW_MODE active=%u\n", unsigned(shadow_budget));
    const bool discard_scratch = warm && fog_percent == 20 && fog_flag("game:\\cordon_spatial_shadow_discard.flag");
    xr_spatial_shadow_discard_scratch(discard_scratch);
    record("CORDON_SPATIAL_SHADOW_DISCARD active=%u\n", unsigned(discard_scratch));
    const bool large_stream = warm && fog_percent == 20 && fog_flag("game:\\cordon_spatial_large_stream.flag");
    xr_spatial_stream_capacity(large_stream);
    record("CORDON_SPATIAL_STREAM_MODE active=%u\n", unsigned(large_stream));
    const bool rolling_stream = (cell_resource_profile || fog_no_alife || (warm && fog_percent == 20));
    xr_spatial_stream_roll(rolling_stream);
    record("CORDON_SPATIAL_ROLLING_STREAM active=%u\n", unsigned(rolling_stream));
    if (warm) strcat_s(Core.Params, sizeof(Core.Params), " -r1_spatial_warm");
    if (warm && fog_flag("game:\\cordon_spatial_panorama.flag"))
        strcat_s(Core.Params, sizeof(Core.Params), " -r1_spatial_panorama");
    if (warm && fog_flag("game:\\cordon_spatial_timeslice.flag"))
        strcat_s(Core.Params, sizeof(Core.Params), " -r1_spatial_timeslice");
    if (warm && fog_flag("game:\\cordon_spatial_pressure.flag"))
        strcat_s(Core.Params, sizeof(Core.Params), " -r1_spatial_pressure");
    if (fog_flag("game:\\cordon_spatial_budget24.flag"))
        strcat_s(Core.Params, sizeof(Core.Params), " -r1_spatial_budget24");
    record("CORDON_SPATIAL_WARM_MODE active=%u\n", unsigned(warm));
    record("FOG_MODE alife=%u percent=%u geometry=%s\n", unsigned(!fog_no_alife), fog_percent,
        resident_geometry ? "resident" : "banked");
#if !defined(XR_SESSION_PREVIEW_MANUAL) && !defined(_DEBUG)
    strcat_s(Core.Params," -preview_load_memory");
#endif
    const HANDLE legacy_flag = CreateFileA("game:\\cordon_route_legacy.flag",GENERIC_READ,FILE_SHARE_READ,
        NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    cordon_optimized = legacy_flag == INVALID_HANDLE_VALUE;
    if (!cordon_optimized) CloseHandle(legacy_flag);
    xr_cordon_sector_enable(cordon_optimized);
    xr_cordon_vertical_enable(cordon_optimized);
    const HANDLE audit_flag=CreateFileA("game:\\cordon_sector_audit.flag",GENERIC_READ,FILE_SHARE_READ,
        NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    cordon_audit=audit_flag!=INVALID_HANDLE_VALUE;
    if (cordon_audit) CloseHandle(audit_flag);
    const HANDLE frame_reference=CreateFileA("game:\\cordon_sector_frame_reference.flag",GENERIC_READ,
        FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    const bool unchanged_path=frame_reference!=INVALID_HANDLE_VALUE;
    if (unchanged_path) CloseHandle(frame_reference);
    xr_cordon_vertical_write_once(!unchanged_path);
    xr_cordon_profile_unchanged_sectors(unchanged_path);
    record("CORDON_SECTOR_FRAME reference=%u\n",unchanged_path?1u:0u);
    const HANDLE eager=CreateFileA("game:\\cordon_geometry_eager.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    const bool policy_first=eager==INVALID_HANDLE_VALUE;
    if (!policy_first) CloseHandle(eager);
    xr_cordon_geometry_open_policy_first(policy_first);
    record("CORDON_GEOMETRY_MODE first=%u\n",policy_first ? 1u : 0u);
    const HANDLE retentionMode=CreateFileA("game:\\cordon_partition_retention.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    partitionedRetention=retentionMode!=INVALID_HANDLE_VALUE;
    if(partitionedRetention) CloseHandle(retentionMode);
    record("CORDON_PARTITION_RETENTION_MODE active=%u\n",unsigned(partitionedRetention));
    const HANDLE no_yield=CreateFileA("game:\\cordon_worker_no_yield.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    const bool skip_yield=no_yield!=INVALID_HANDLE_VALUE;
    if (skip_yield) CloseHandle(no_yield);
    xr_cordon_worker_configure(skip_yield);
    const HANDLE shared_core=CreateFileA("game:\\cordon_worker_shared_core.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    const bool separate_core=shared_core==INVALID_HANDLE_VALUE;
    if (!separate_core) CloseHandle(shared_core);
    xr_cordon_worker_set_placement(separate_core);
    record("CORDON_WORKER_PLACEMENT separate=%u\n",separate_core ? 1u : 0u);
    const HANDLE trace_file=CreateFileA("game:\\cordon_geometry_windows.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    traceGeometry=trace_file!=INVALID_HANDLE_VALUE;
    if (traceGeometry) CloseHandle(trace_file);
    record("CORDON_GEOMETRY_WINDOWS trace=%u\n",traceGeometry ? 1u : 0u);
    const HANDLE vertex_spans=CreateFileA("game:\\cordon_vertex_spans.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    retainVertexSpans=vertex_spans!=INVALID_HANDLE_VALUE;
    if (retainVertexSpans) CloseHandle(vertex_spans);
    record("CORDON_VERTEX_SPAN_MODE active=%u\n",retainVertexSpans ? 1u : 0u);
    const HANDLE index_edges=CreateFileA("game:\\cordon_index_edges.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    retainIndexEdges=!traceGeometry && index_edges!=INVALID_HANDLE_VALUE;
    if (index_edges!=INVALID_HANDLE_VALUE) CloseHandle(index_edges);
    record("CORDON_INDEX_EDGE_MODE active=%u\n",retainIndexEdges ? 1u : 0u);
    const HANDLE packed_indices=CreateFileA("game:\\cordon_index_packed.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    packedIndexResponse=retainIndexEdges && packed_indices!=INVALID_HANDLE_VALUE;
    if (packed_indices!=INVALID_HANDLE_VALUE) CloseHandle(packed_indices);
    record("CORDON_INDEX_PACKED_MODE active=%u\n",unsigned(packedIndexResponse));
    const HANDLE vertex_batches=CreateFileA("game:\\cordon_vertex_batches.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    vertexBatches=retainVertexSpans && vertex_batches!=INVALID_HANDLE_VALUE;
    if (vertex_batches!=INVALID_HANDLE_VALUE) CloseHandle(vertex_batches);
    record("CORDON_VERTEX_BATCH_MODE active=%u\n",unsigned(vertexBatches));
    const HANDLE gapFlag=CreateFileA("game:\\cordon_geometry_gap.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    const HANDLE denyFlag=CreateFileA("game:\\cordon_geometry_gap_denied.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    vertexGap=vertexBatches && gapFlag!=INVALID_HANDLE_VALUE;
    vertexGapDenied=vertexGap && denyFlag!=INVALID_HANDLE_VALUE;
    if (gapFlag!=INVALID_HANDLE_VALUE) CloseHandle(gapFlag);
    if (denyFlag!=INVALID_HANDLE_VALUE) CloseHandle(denyFlag);
    record("CORDON_VERTEX_GAP_MODE active=%u denied=%u\n",unsigned(vertexGap),unsigned(vertexGapDenied));
    const HANDLE spareFlag=CreateFileA("game:\\cordon_spare_bank.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    const HANDLE spareDenyFlag=CreateFileA("game:\\cordon_spare_bank_denied.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    spareBank=spareFlag!=INVALID_HANDLE_VALUE;
    spareBankDenied=spareBank && spareDenyFlag!=INVALID_HANDLE_VALUE;
    if (spareFlag!=INVALID_HANDLE_VALUE) CloseHandle(spareFlag);
    if (spareDenyFlag!=INVALID_HANDLE_VALUE) CloseHandle(spareDenyFlag);
    record("CORDON_SPARE_BANK_MODE active=%u denied=%u\n",unsigned(spareBank),unsigned(spareBankDenied));
    const HANDLE smartZoneFlag=CreateFileA("game:\\cordon_smart_zone_profile.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    smartZoneTrace=smartZoneFlag!=INVALID_HANDLE_VALUE;
    if (smartZoneTrace) CloseHandle(smartZoneFlag);
    record("SMART_ZONE_PROFILE active=%u\n",unsigned(smartZoneTrace));
    const HANDLE dwellFlag=CreateFileA("game:\\cordon_scheduler_dwell.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    schedulerDwell=dwellFlag!=INVALID_HANDLE_VALUE;
    if (schedulerDwell) CloseHandle(dwellFlag);
    record("CORDON_DWELL_MODE active=%u\n",unsigned(schedulerDwell));
    const HANDLE phaseFlag=CreateFileA("game:\\cordon_smart_zone_phases.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    smartZonePhases=schedulerDwell && phaseFlag!=INVALID_HANDLE_VALUE;
    if (phaseFlag!=INVALID_HANDLE_VALUE) CloseHandle(phaseFlag);
    record("SMART_ZONE_PHASE_MODE active=%u\n",unsigned(smartZonePhases));
    const HANDLE innerFlag=CreateFileA("game:\\cordon_smart_zone_inner.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    smartZoneInner=smartZonePhases && innerFlag!=INVALID_HANDLE_VALUE;
    if (innerFlag!=INVALID_HANDLE_VALUE) CloseHandle(innerFlag);
    record("SMART_ZONE_INNER_MODE active=%u\n",unsigned(smartZoneInner));
    const HANDLE collectorFlag=CreateFileA("game:\\cordon_smart_zone_gc.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    smartZoneCollector=smartZoneInner && collectorFlag!=INVALID_HANDLE_VALUE;
    if (collectorFlag!=INVALID_HANDLE_VALUE) CloseHandle(collectorFlag);
    const HANDLE functionsFlag=CreateFileA("game:\\cordon_smart_zone_functions.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    smartZoneFunctions=smartZoneCollector && functionsFlag!=INVALID_HANDLE_VALUE;
    if (functionsFlag!=INVALID_HANDLE_VALUE) CloseHandle(functionsFlag);
    record("SMART_ZONE_GC_MODE active=%u functions=%u\n",unsigned(smartZoneCollector),unsigned(smartZoneFunctions));
    const HANDLE iniFlag=CreateFileA("game:\\cordon_smart_zone_ini.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    smartZoneIni=smartZoneInner && iniFlag!=INVALID_HANDLE_VALUE;
    if (iniFlag!=INVALID_HANDLE_VALUE) CloseHandle(iniFlag);
    record("SMART_ZONE_INI_MODE active=%u\n",unsigned(smartZoneIni));
    const HANDLE iniSessionFlag=CreateFileA("game:\\cordon_ini_session.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (iniSessionFlag!=INVALID_HANDLE_VALUE) {
        char mode=0;
        DWORD received=0;
        if (ReadFile(iniSessionFlag,&mode,1,&received,NULL) && received==1 && (mode=='1' || mode=='2'))
            iniSessionMode=unsigned(mode-'0');
        CloseHandle(iniSessionFlag);
    }
    xr_script_ini_configure(iniSessionMode);
    record("CORDON_INI_SESSION_MODE active=%u\n",iniSessionMode);
    const HANDLE spikeTraceFlag=CreateFileA("game:\\cordon_spike_trace.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    traceDwellSpikes=iniSessionMode && schedulerDwell && spikeTraceFlag!=INVALID_HANDLE_VALUE;
    if (spikeTraceFlag!=INVALID_HANDLE_VALUE) CloseHandle(spikeTraceFlag);
    record("CORDON_SPIKE_MODE active=%u\n",unsigned(traceDwellSpikes));
    const HANDLE vertex_extent=CreateFileA("game:\\cordon_vertex_extent.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    earlyVertexExtent=retainVertexSpans && vertex_extent!=INVALID_HANDLE_VALUE;
    if (vertex_extent!=INVALID_HANDLE_VALUE) CloseHandle(vertex_extent);
    record("CORDON_VERTEX_EXTENT_MODE active=%u\n",unsigned(earlyVertexExtent));
    const HANDLE vertex_split=CreateFileA("game:\\cordon_vertex_split.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    splitVertexBanks=vertex_split!=INVALID_HANDLE_VALUE;
    if (splitVertexBanks) CloseHandle(vertex_split);
    const HANDLE vertex_trace=CreateFileA("game:\\cordon_vertex_bank_trace.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    traceVertexBanks=vertex_trace!=INVALID_HANDLE_VALUE;
    if (traceVertexBanks) CloseHandle(vertex_trace);
    record("CORDON_VERTEX_BANK_MODE split=%u trace=%u\n",unsigned(splitVertexBanks),unsigned(traceVertexBanks));
    const HANDLE vertex_quarter=CreateFileA("game:\\cordon_vertex_quarter.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    quarterVertexBanks=vertex_quarter!=INVALID_HANDLE_VALUE;
    if (quarterVertexBanks) CloseHandle(vertex_quarter);
    const HANDLE mixed=CreateFileA("game:\\cordon_vertex_mixed.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    mixedVertexBanks=mixed!=INVALID_HANDLE_VALUE;
    if (mixedVertexBanks) CloseHandle(mixed);
    const HANDLE bind=CreateFileA("game:\\cordon_bind_profile.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    bindProfile=bind!=INVALID_HANDLE_VALUE;
    if (bindProfile) CloseHandle(bind);
    record("CORDON_VERTEX_BANK_MIXED active=%u\n",unsigned(mixedVertexBanks));
    const HANDLE treeWindows=CreateFileA("game:\\cordon_tree_index_windows.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    treeIndexWindows=treeWindows!=INVALID_HANDLE_VALUE;
    if (treeIndexWindows) CloseHandle(treeWindows);
    record("CORDON_TREE_INDEX_WINDOWS active=%u\n",unsigned(treeIndexWindows));
    const HANDLE farTrees=CreateFileA("game:\\cordon_far_tree_indices.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (farTrees!=INVALID_HANDLE_VALUE) { CloseHandle(farTrees); pinFarTreeIndices=treeIndexWindows; }
    record("CORDON_FAR_TREE_INDICES active=%u\n",unsigned(pinFarTreeIndices));
    const HANDLE actions=CreateFileA("game:\\cordon_particle_action_counts.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    particleActionCounts=actions!=INVALID_HANDLE_VALUE;
    if (particleActionCounts) CloseHandle(actions);
    record("CORDON_PARTICLE_ACTION_COUNTS active=%u\n",unsigned(particleActionCounts));
    const HANDLE sphere=CreateFileA("game:\\cordon_sphere_random_accel.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    xr_sphere_random_accel_enabled=true;
    if (sphere!=INVALID_HANDLE_VALUE) CloseHandle(sphere);
    record("CORDON_SPHERE_RANDOM_ACCEL active=%u\n",unsigned(xr_sphere_random_accel_enabled));
    const HANDLE colorSize=CreateFileA("game:\\cordon_color_size.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    xr_color_size_enabled=colorSize!=INVALID_HANDLE_VALUE;
    if (xr_color_size_enabled) CloseHandle(colorSize);
    const HANDLE fixture=CreateFileA("game:\\cordon_color_size_fixture.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    verifyColorSize=fixture!=INVALID_HANDLE_VALUE;
    if (verifyColorSize) CloseHandle(fixture);
    record("CORDON_COLOR_SIZE active=%u fixture=%u\n",unsigned(xr_color_size_enabled),unsigned(verifyColorSize));
    const HANDLE fastColor=CreateFileA("game:\\cordon_color_pack.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    xr_fast_particle_color_enabled=true;
    if (fastColor!=INVALID_HANDLE_VALUE) CloseHandle(fastColor);
    const HANDLE colorFixture=CreateFileA("game:\\cordon_color_pack_fixture.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    verifyColorPack=colorFixture!=INVALID_HANDLE_VALUE;
    if (verifyColorPack) CloseHandle(colorFixture);
    record("CORDON_COLOR_LIVE active=%u fixture=%u\n",unsigned(xr_fast_particle_color_enabled),unsigned(verifyColorPack));
    const HANDLE npc=CreateFileA("game:\\cordon_npc_base_cost.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    npc_base_cost::enabled=npc!=INVALID_HANDLE_VALUE;
    if (npc_base_cost::enabled) CloseHandle(npc);
    const HANDLE luaProfile=CreateFileA("game:\\cordon_npc_lua_profile.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    npc_lua_detail::profile=luaProfile!=INVALID_HANDLE_VALUE;
    if (npc_lua_detail::profile) CloseHandle(luaProfile);
    const HANDLE luaTrim=CreateFileA("game:\\cordon_npc_lua_trim.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    npc_lua_detail::trim=luaTrim!=INVALID_HANDLE_VALUE;
    if (npc_lua_detail::trim) CloseHandle(luaTrim);
    record("CORDON_NPC_BASE_COST active=%u\n",unsigned(npc_base_cost::enabled));
    const HANDLE meshPoolFlag=CreateFileA("game:\\cordon_mesh_pool.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    cordonMeshPool=meshPoolFlag!=INVALID_HANDLE_VALUE;
    if (cordonMeshPool) CloseHandle(meshPoolFlag);
    const HANDLE meshReadyFlag=CreateFileA("game:\\cordon_mesh_ready.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    cordonMeshReady=cordonMeshPool && meshReadyFlag!=INVALID_HANDLE_VALUE;
    if (meshReadyFlag!=INVALID_HANDLE_VALUE) CloseHandle(meshReadyFlag);
    record("CORDON_MESH_POOL active=%u\n",unsigned(cordonMeshPool));
    record("CORDON_MESH_READY active=%u quantum=%u\n",unsigned(cordonMeshReady),cordonMeshPool ? cordon_mesh_quantum() : 0);
    const HANDLE gcBatch=CreateFileA("game:\\cordon_gc_batch.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    xr_cordon_batch_sweep=gcBatch!=INVALID_HANDLE_VALUE;
    if (xr_cordon_batch_sweep) CloseHandle(gcBatch);
    const HANDLE gcFixture=CreateFileA("game:\\cordon_gc_fixture.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (gcFixture!=INVALID_HANDLE_VALUE) {
        CloseHandle(gcFixture);
        unsigned steps=0,sweep=0,cycles=0,mutator=0;
        const bool valid=verify_sweep_batches(steps,sweep,cycles,mutator);
        record("CORDON_GC_FIXTURE ok=%u steps=%u sweep=%u cycles=%u retained=%u\n",unsigned(valid),steps,sweep,cycles,mutator);
        if (!valid) return 197;
    }
    record("CORDON_GC_BATCH active=%u\n",xr_cordon_batch_sweep);
    if (fog_flag("game:\\cordon_level_gc_slice_fixture.flag")) {
        unsigned compared=0, retained=0, yielded=0;
        const bool ok=verify_gc_slice(compared,retained,yielded) && xr_lua_gc_slice_reset();
        record("CORDON_LUA_SLICE_FIXTURE ok=%u requests=%u retained=%u yielded=%u\n",unsigned(ok),compared,retained,yielded);
        if (!ok) { write_trace(); return 197; }
    }
    if (fog_flag("game:\\cordon_level_gc_slice.flag")) {
        LARGE_INTEGER frequency;
        QueryPerformanceFrequency(&frequency);
        level_gc_budget_ticks = u64(frequency.QuadPart)/500;
    }
    if (fog_flag("game:\\cordon_userdata_span_fixture.flag")) {
        const bool normal = userdata_span_fixture::compare(false);
        UserdataSpanStats first;
        xr_userdata_span_snapshot(&first);
        const bool full = userdata_span_fixture::compare(true);
        UserdataSpanStats second;
        xr_userdata_span_snapshot(&second);
        const bool ok = normal && full && first.skipped>0 && second.skipped==first.skipped;
        record("CORDON_USERDATA_FIXTURE ok=%u normal=%u full=%u skipped=%u full_skipped=%u\n",
            unsigned(ok),unsigned(normal),unsigned(full),first.skipped,second.skipped-first.skipped);
        if (!ok) { write_trace(); return 198; }
        xr_userdata_span_reset_stats();
    }
    userdata_spans_enabled = fog_flag("game:\\cordon_userdata_spans.flag");
    record("CORDON_USERDATA_SPANS active=%u\n",unsigned(userdata_spans_enabled));
    level_gc_atomic::enabled = fog_flag("game:\\cordon_level_gc_atomic.flag");
    record("CORDON_LUA_ATOMIC active=%u\n",unsigned(level_gc_atomic::enabled));
    record("CORDON_LUA_SLICE active=%u budget_ticks=%I64u\n",unsigned(level_gc_budget_ticks!=0),level_gc_budget_ticks);
    const HANDLE tableLookup=CreateFileA("game:\\cordon_lua_table_lookup.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    xr_lua_table_fast=tableLookup!=INVALID_HANDLE_VALUE;
    if (xr_lua_table_fast) CloseHandle(tableLookup);
    const HANDLE tableFixture=CreateFileA("game:\\cordon_lua_table_fixture.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (tableFixture!=INVALID_HANDLE_VALUE) {
        CloseHandle(tableFixture);
        if (!verify_lookup()) return 198;
    }
    record("CORDON_VM_LOOKUP active=%u\n",xr_lua_table_fast);
    xr_sound_lookup_mode=1;
    const HANDLE soundAudit=CreateFileA("game:\\cordon_sound_lookup_audit.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (soundAudit!=INVALID_HANDLE_VALUE) { CloseHandle(soundAudit); xr_sound_lookup_mode=2; }
    record("CORDON_SOUND_LOOKUP active=%u\n",xr_sound_lookup_mode);
    xr_sound_lookup_begin_session();
    xr_archive_audio_thread=GetCurrentThreadId();
    xr_archive_audio_mode=1;
    const HANDLE archiveAudioAudit=CreateFileA("game:\\cordon_audio_archive_audit.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (archiveAudioAudit!=INVALID_HANDLE_VALUE) { CloseHandle(archiveAudioAudit); xr_archive_audio_mode=2; }
    record("CORDON_AUDIO_ARCHIVE active=%u\n",xr_archive_audio_mode);
    const unsigned visual_lookup = fog_flag("game:\\cordon_visual_lookup_verify.flag") ? cell_visual_lookup::Verify :
        (fog_flag("game:\\cordon_visual_lookup_control.flag") ? cell_visual_lookup::Control : cell_visual_lookup::Use);
    xr_cell_visual_lookup_mode(visual_lookup);
    const bool quiet_r1 = true;
    xr_cell_visual_lookup_timing(!quiet_r1);
    cell_shader_pair::measure_calls = !quiet_r1;
    record("CORDON_R1_QUIET active=%u\n",unsigned(quiet_r1));
    cell_shader_pair::mode = fog_flag("game:\\cordon_cell_shader_verify.flag") ? cell_shader_pair::Verify :
        (fog_flag("game:\\cordon_cell_shader_control.flag") ? cell_shader_pair::Control : cell_shader_pair::Use);
    record("CORDON_CELL_SHADER mode=%u\n",unsigned(cell_shader_pair::mode));
    record("CORDON_VISUAL_LOOKUP mode=%u\n",visual_lookup);
    if (fog_flag("game:\\cordon_dds_archive_verify.flag")) xr_archive_dds_mode=3;
    else if (fog_flag("game:\\cordon_dds_archive_reuse.flag")) xr_archive_dds_mode=2;
    else xr_archive_dds_mode=1;
    record("CORDON_DDS_ARCHIVE active=%u\n",xr_archive_dds_mode);
    const unsigned dds_ahead = fog_flag("game:\\cordon_cell_dds_ahead_verify.flag") ? 2u :
        (fog_flag("game:\\cordon_cell_dds_ahead.flag") ? 1u : 0u);
    xr_dds_ahead_config(dds_ahead);
    record("CORDON_DDS_AHEAD mode=%u\n",dds_ahead);
    if (fog_flag("game:\\cordon_level_gc_step_4.flag")) psLUA_GCSTEP = 4;
    record("CORDON_LEVEL_GC_BUDGET step=%d\n",psLUA_GCSTEP);
    xr_level_mark_trace = fog_flag("game:\\cordon_level_gc_mark.flag");
    record("CORDON_LUA_MARK active=%u\n",xr_level_mark_trace);
    scheduler_frame::check_each = fog_flag("game:\\cordon_scheduler_each.flag");
    record("CORDON_ENGINE_SCHEDULER each=%u\n",unsigned(scheduler_frame::check_each));
    const unsigned compact_mode = fog_flag("game:\\cordon_compact_tail_verify.flag") ? 2u :
        1u;
    xr_compact_tail_config(compact_mode);
    record("CORDON_COMPACT_TAIL mode=%u\n",compact_mode);
    const unsigned batch_mode = fog_flag("game:\\cordon_r1_batch_verify.flag") ? 3 :
        fog_flag("game:\\cordon_r1_batch_reuse.flag") ? 2 :
        fog_flag("game:\\cordon_r1_batch_control.flag") ? 1 : 0;
    r1_batch_lookup::xr_r1_batch_mode(batch_mode);
    record("CORDON_R1_BATCH mode=%u\n",batch_mode);
    primary_bone_key_profile::xr_skip_primary_bone_key = fog_flag("game:\\cordon_skip_primary_bone_key.flag");
    record("CORDON_BONE_KEYS omit_primary=%u\n",unsigned(primary_bone_key_profile::xr_skip_primary_bone_key));
    xr_voice_variants_mode=1;
    const HANDLE voiceAudit=CreateFileA("game:\\cordon_voice_variants_audit.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (voiceAudit!=INVALID_HANDLE_VALUE) { CloseHandle(voiceAudit); xr_voice_variants_mode=2; }
    record("CORDON_VOICE_VARIANTS_MODE active=%u\n",xr_voice_variants_mode);
    xr_ogg_metadata_mode=1;
    const HANDLE oggAudit=CreateFileA("game:\\cordon_ogg_metadata_audit.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if (oggAudit!=INVALID_HANDLE_VALUE) { CloseHandle(oggAudit); xr_ogg_metadata_mode=2; }
    record("CORDON_OGG_METADATA_MODE active=%u\n",xr_ogg_metadata_mode);
    xr_ogg_setup_mode=1;
    record("CORDON_OGG_SETUP active=%u bytes=%u\n",xr_ogg_setup_mode,xr_ogg_setup_storage());
    xr_asset_spawn_detail_enable(true);
    resource_profile_thread=(gameplay_atp_profile || gameplay_saved_menu_probe)?GetCurrentThreadId():0;
    visual_profile_thread=gameplay_atp_profile?resource_profile_thread:0;
    if (gameplay_atp_profile && fog_flag("game:\\cordon_atp_skin_fast.flag")) palette_mode=1;
    if (gameplay_atp_profile && fog_flag("game:\\cordon_atp_skin_compare.flag")) palette_mode=2;
    record("CORDON_ATP_PALETTE_MODE enabled=%u\n",palette_mode);
    record("CORDON_BIND_PROFILE active=%u\n",unsigned(bindProfile));
    record("CORDON_VERTEX_BANK_PARTS value=%u\n",geometry_vertex_bank_parts());
    modelViews=true;
    record("MODEL_VIEW_MODE active=%u\n",unsigned(modelViews));
    const HANDLE legacy = CreateFileA("game:\\cordon_model_input_reference.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    nativeModelInputs=legacy==INVALID_HANDLE_VALUE;
    if (legacy!=INVALID_HANDLE_VALUE) CloseHandle(legacy);
    record("MODEL_INPUT_MODE compact=%u\n",unsigned(nativeModelInputs));
    xr_cordon_cpu_profile_enable();
    record("CORDON_WORKER_MODE skip_yield=%u\n",skip_yield ? 1u : 0u);
    const HANDLE immediate_log=CreateFileA("game:\\cordon_log_immediate.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    immediate_route_log=immediate_log!=INVALID_HANDLE_VALUE;
    if (immediate_route_log) CloseHandle(immediate_log);
    record("CORDON_PERSIST_LOG_MODE immediate=%u\n",immediate_route_log ? 1u : 0u);
    xr_cordon_sector_audit(cordon_audit);
    xr_cordon_vertical_audit(cordon_audit);
    const HANDLE switchSecondsFlag=CreateFileA("game:\\cordon_switch_seconds.flag",GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    const bool switchSeconds=switchSecondsFlag!=INVALID_HANDLE_VALUE;
    if (switchSeconds) CloseHandle(switchSecondsFlag);
    xr_alife_switch_budget(switchSeconds);
    record("CORDON_SWITCH_SECONDS active=%u\n",unsigned(switchSeconds));
    record("CORDON_SECTOR_MODE optimized=%u audit=%u\n",cordon_optimized?1u:0u,cordon_audit?1u:0u);
    g_temporary_stuff=&trivial_encryptor::decode;compute_build_id();
#ifdef XR_SESSION_PREVIEW_MANUAL
    const char* manualFailure=preview_route.load();
    if(manualFailure){record("CYCLE_ROUTE_FAILURE reason=%s main_return=24\n",manualFailure);write_trace();return 24;}
    record("CYCLE_MANUAL_MODE maps=%u advance=back_tap quit=back_hold\n",preview_route.size()-1);
#else
    const char* route_failure=preview_route.load();
    if (route_failure) {
        record("CYCLE_ROUTE_FAILURE reason=%s main_return=24\n",route_failure);
        write_trace();
        CloseHandle(journal);
        return 24;
    }
    record("CYCLE_ROUTE visits=%u\n",preview_route.size());
#endif
    frame_frequency=u64(frequency.QuadPart);
    const DWORD log_attrs=GetFileAttributesA("game:\\detailed_log.flag");
    detailed_player_log=log_attrs!=DWORD(-1) && !(log_attrs & FILE_ATTRIBUTE_DIRECTORY);
    player_log_limit=detailed_player_log ? 32768u : 4096u;
    startup_log=CreateFileA("game:\\session_preview_cycle_startup.log",GENERIC_WRITE,
        FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(startup_log==INVALID_HANDLE_VALUE){CloseHandle(journal);return 23;}
    DeleteFileA(startup_fault_path);
    write_startup_line(detailed_player_log ? "STARTUP_LOG_BEGIN mode=detail bounded=32768 flush=each_line" :
        (immediate_route_log ? "STARTUP_LOG_BEGIN mode=compact bounded=4096 flush=each_line" :
                               "STARTUP_LOG_BEGIN mode=compact bounded=4096 flush=batch"));
    for(u32 cycle=0;cycle<1;++cycle){
        LARGE_INTEGER started,ended;QueryPerformanceCounter(&started);check(absent(),"owners_absent",cycle);
        xr_native_core_stats before,after;xr_native_core_memory_snapshot(before);
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
        xr_native_lifetime_begin();
#endif
        char application_name[32];sprintf_s(application_name,"session_preview_cycle_c%u",cycle);
        stage("Core_initialize",cycle);Core._initialize(application_name,core_log,TRUE,"game:\\application_boot_fs.ltx");CreateLog(FALSE);
        check(xr_FS && xr_EFS && LogFile && FS.m_Flags.is(CLocatorAPI::flReady),"Core_ready",cycle);
        if (!cycle) {
            xr_rain_config_xbox::Settings rain_settings={650,450,124};
            const char* policy=player_rain_policy(rain_settings);
            xr_player_set_rain_limit(rain_settings.max_streaks);
            xr_player_set_rain_presentation(.01f*rain_settings.dynamic_radius_cm,.01f*rain_settings.streak_width_pct);
            char msg[160];
            const int n=sprintf_s(msg,sizeof(msg),"RAIN_VISUAL_PROFILE max_streaks=%u radius_cm=%u width_pct=%u source=%s\n",
                rain_settings.max_streaks,rain_settings.dynamic_radius_cm,rain_settings.streak_width_pct,policy);
            DWORD wrote=0;
            if(n<=0 || !WriteFile(journal,msg,DWORD(n),&wrote,NULL) || wrote!=DWORD(n)) stage_error=true;
            if(n>0) record("%s",msg);
        }
        if (verifyColorPack) {
            u64 packProof[23]={};
            const bool validPack=xr_verify_live_color_pack(packProof);
            record("CORDON_COLOR_LIVE_VERIFY ok=%u cases=%I64u particles=%I64u differences=%I64u packed=%I64u stock=%I64u\n",
                unsigned(validPack),packProof[0],packProof[1],packProof[2],packProof[3],packProof[4]);
            for (unsigned i=0;i<6;++i)
                record("CORDON_COLOR_LIVE_TIME pair=%u count=%I64u stock=%I64u packed=%I64u hz=%I64d\n",
                    i,packProof[5+3*i],packProof[6+3*i],packProof[7+3*i],frequency.QuadPart);
        }
        if (verifyColorSize) {
            u64 pairProof[21]={};
            const bool validPair=xr_verify_particle_color_size(pairProof);
            record("CORDON_COLOR_SIZE_VERIFY ok=%u cases=%I64u particles=%I64u differences=%I64u\n",
                unsigned(validPair),pairProof[0],pairProof[1],pairProof[2]);
            for (unsigned i=0;i<6;++i)
                record("CORDON_COLOR_SIZE_TIME pair=%u count=%I64u stock=%I64u fused=%I64u hz=%I64d\n",
                    i,pairProof[3+3*i],pairProof[4+3*i],pairProof[5+3*i],frequency.QuadPart);
        }
        if (particleActionCounts) {
            u64 proof[18];
            const bool validSphere=xr_verify_sphere_random_accel(proof);
            record("CORDON_SPHERE_VERIFY ok=%u cases=%I64u particles=%I64u differences=%I64u rng_differences=%I64u first_difference=%I64u timed_particles=%I64u\n",
                unsigned(validSphere),proof[0],proof[1],proof[2],proof[3],proof[4],proof[5]);
            for (unsigned pair=0;pair<6;++pair)
                record("CORDON_SPHERE_TIME pair=%u stock=%I64u fast=%I64u hz=%I64d\n",
                    pair,proof[6+2*pair],proof[7+2*pair],frequency.QuadPart);
            if (!validSphere) xr_sphere_random_accel_enabled=false;
        }
        stage("InitSettings",cycle);InitSettings();check(pSettings && pGameIni,"settings_ready",cycle);
        const SettingsValues system=settings_values(*pSettings),game=settings_values(*pGameIni);
        record("VALUES cycle=%u system_sections=%u system_items=%u system_digest=%08x game_sections=%u game_items=%u game_digest=%08x\n",cycle,system.sections,system.items,system.digest,game.sections,game.items,game.digest);
        const float factor=pSettings->r_float("alife","time_factor");
        stage("InitEngine",cycle);g_bIntroFinished=TRUE;InitEngine();check(PSGP.skin1W && PSGP.skin2W && PSGP.m44_mul && PSGP.transfer && PSGP.memCopy && !PSGP.memFill && PSGP.memFill32,"Engine_initialized",cycle);
        stage("Console_Input",cycle);InitConsole();InitInput();check(Console && pInput,"Console_Input_ready",cycle);
        stage("Engine_modules",cycle);Engine.External.Initialize();check(Engine.External.pCreate==&xrFactory_Create && Engine.External.pDestroy==&xrFactory_Destroy && ::Render,"modules_bound",cycle);
        check(_valid(factor) && factor>=0 && g_fTimeFactor==factor,"clock_from_config",cycle);
        record("CLOCK cycle=%u expected=%.9g actual=%.9g\n",cycle,factor,g_fTimeFactor);
        if (prepared_dry_weather) {
            g_qwStartGameTime = g_qwEStartGameTime = 48600000;
            g_fTimeFactor = 0.f;
            record("CORDON_RT_FIXED_WEATHER clock_ms=48600000 factor=0\n");
        }
        xr_session_observe_xbox::reset();Observer* owned_observer=xr_new<Observer>(cycle);Observer& observer=*owned_observer;observer.attach();const u32 old_workers=worker_returns,old_quits=quit_acks;
        if (cell_manual) xr_input_enable_preview_selection_xbox(true);
#ifdef XR_SESSION_PREVIEW_MANUAL
        xr_input_enable_preview_selection_xbox(true);
#endif
        // The main menu queues the start event from its original difficulty callback.
        stage("Startup",cycle);run_with_startup_exception_trace();stage("Startup_returned",cycle);
        check(observer.starts==1,"AppStart_executed",cycle);check(observer.ends==1 && observer.ended_clean,"AppEnd_executed",cycle);
        check(observer.vm_ready,"real_game_VM_factory",cycle);check(observer.graphics_ready,"real_graphics_sound",cycle);
#ifdef XR_SESSION_PREVIEW_MANUAL
        xr_input_enable_preview_selection_xbox(false);
        check(observer.level_actor_ready,"real_cordon_actor_and_simulator",cycle);
        check(observer.finished_visits>0,"manual_has_ready_location",cycle);
        check(observer.valid_frames,"all_manual_working_frames_valid",cycle);
#else
        const bool manual_menu_exit = observer.manual_menu_only();
        check(manual_menu_exit || (observer.level_actor_ready && observer.running),
            manual_menu_exit?"manual_menu_only_exit":"real_cordon_actor_and_simulator",cycle);
        const unsigned expected_visits = cell_pack ? 1 : (fog_round_trip ? observer.round_trip_visit_count() :
            Observer::fog_sites*Observer::fog_windows+Observer::spatial_walk_legs);
        check(manual_menu_exit || observer.finished_visits==expected_visits,
            manual_menu_exit?"manual_menu_no_level_requested":"all_requested_visits_complete",cycle);
        check((manual_menu_exit || observer.running) && observer.valid_frames,"all_working_frames_valid",cycle);
#endif
        record("PLAYER_UPDATES completed=%u level=%u client=%u server=%u physics=%u\n",observer.completed,observer.last_counts.values[0]-observer.first_counts.values[0],observer.last_counts.values[1]-observer.first_counts.values[1],observer.last_counts.values[2]-observer.first_counts.values[2],observer.last_counts.values[3]-observer.first_counts.values[3]);
        record("PLAYER_MAIN_MENU frames=%u\n",observer.main_menu_frames);

#ifdef XR_SESSION_PREVIEW_MANUAL
        check(observer.manual_updates_valid(),"real_manual_update_sequence",cycle);
#else
        check(observer.valid_frames && (manual_menu_exit || observer.finished_visits==expected_visits),
            manual_menu_exit?"manual_menu_frames_valid":"real_update_sequences_on_cordon",cycle);
#endif
        record("PLAYER_OBSERVATION frames=%u movement=%u camera=%u captures=%u smoke=%u\n",observer.completed,observer.movement_seen?1:0,observer.camera_seen?1:0,observer.capture_count,smoke_frames);
        trace_window("first",first_window);trace_window("last",last_window);trace_window("current",current_window);
        record("PLAYER_INVENTORY_SUMMARY observed_open_frames=%u smoke=%u final_open=%u\n",inventory_frames,smoke_inventory?1u:0u,inventory_open?1u:0u);
#ifdef XR_SESSION_PREVIEW_MANUAL
        check(observer.captures_ok,"manual_captures_if_requested",cycle);
#else
        check(observer.captures_ok && (manual_menu_exit || observer.finished_visits==expected_visits) &&
            (!fog_round_trip || observer.capture_count==Observer::round_trip_captures),"real_front_capture",cycle);
#endif
        check(!Console && !pInput && !pSettings && !pGameIni && !::Sound && !::Render && !Engine.External.pCreate && !Engine.External.pDestroy &&
            !pApp && !g_pGamePersistent && !g_pGameLevel && !ph_world && g_loading_events.empty() && !g_ai_space && !g_object_factory && !Device.b_is_Ready && !HW.pDevice && !Device.Resources && !Device.Statistic && g_fTimeFactor<0.f,"Startup_owner_cleanup",cycle);
        check(worker_returns==old_workers+1 && quit_acks==old_quits+1,"real_worker_quit_completion",cycle);
        record("STARTUP cycle=%u starts=%u ends=%u frames=%u workers=%u quits=%u frame_mt_in_process=%u render_in_process=%u\n",cycle,observer.starts,observer.ends,observer.frames,worker_returns-old_workers,quit_acks-old_quits,Device.seqFrameMT.in_process,Device.seqRender.in_process);
        xr_delete(owned_observer);stage("Core_destroy",cycle);Core._destroy();if (!pda_pages::pcm_flush()) stage_error=true;xr_native_core_memory_snapshot(after);
#ifdef XR_NATIVE_CORE_LIFETIME_AUDIT
        char audit_path[128];sprintf_s(audit_path,"game:\\application_boot_memory_c%u.txt",cycle);
        if(!xr_native_lifetime_dump(audit_path))stage_error=true;
#endif
        check(before.live_bytes==after.live_bytes && before.live_blocks==after.live_blocks && before.errors==after.errors && !after.errors,"owned_memory_balance",cycle);
        record("MEMORY cycle=%u before=%I64u after=%I64u before_blocks=%I64u after_blocks=%I64u high=%I64u errors=%u\n",cycle,before.live_bytes,after.live_bytes,before.live_blocks,after.live_blocks,after.peak_bytes,after.errors);
        check(absent() && !LogFile && !g_pStringContainer && !g_pSharedMemoryContainer,"Core_cleanup",cycle);
        QueryPerformanceCounter(&ended);double seconds=double(ended.QuadPart-started.QuadPart)/double(frequency.QuadPart);check(seconds>=0 && seconds<1.e100,"lifetime_duration_finite",cycle);record("CYCLE cycle=%u seconds=%.9g\n",cycle,seconds);
        // Phase-boundary evidence survives a later-cycle failure. A partial
        // trace has no final success marker and cannot pass the host gates.
        if(!write_trace())stage_error=true;
    }
    if (xr_sound_lookup_mode==2) {
        u32 audited, mismatches;
        xr_sound_lookup_audit_totals(&audited,&mismatches);
        record("CORDON_SOUND_LOOKUP_AUDIT checked=%u mismatches=%u\n",audited,mismatches);
        if (!audited || mismatches) stage_error=true;
    }
    sound_lookup::Frame lookupSummary;
    xr_sound_lookup_end_session(&lookupSummary);
    record("CORDON_SOUND_LOOKUP_TOTAL calls=%u hits=%u comparisons=%u indexed=%u fallback=%u ticks=%I64u hz=%I64u\n",
        lookupSummary.calls,lookupSummary.hits,lookupSummary.comparisons,lookupSummary.indexed,
        lookupSummary.fallback,lookupSummary.ticks,u64(frequency.QuadPart));
    visual_profile_thread=0;
    resource_profile_thread=0;
    xr_asset_spawn_detail_enable(false);
    print_asset_peaks(u64(frequency.QuadPart));
    xr_ogg_sample oggTotals;
    xr_ogg_metadata_total(&oggTotals);
    print_ogg_metadata(oggTotals,2,0,0);
    if (xr_ogg_metadata_mode==2 && (!oggTotals.checked || oggTotals.different)) stage_error=true;
    voice_variants::Counters variantTotals;
    xr_voice_variants_total(&variantTotals);
    print_voice_variants(variantTotals,2,0,0);
    if (xr_voice_variants_mode==2 && (!variantTotals.checked || variantTotals.different)) stage_error=true;
    asset_spawn_detail::Read archiveReads;
    xr_archive_audio_detail(&archiveReads);
    record("CORDON_AUDIO_ARCHIVE_RESULT calls=%I64u borrowed=%I64u fallback=%I64u checked=%I64u different=%I64u bytes=%I64u ticks=%I64u hz=%I64u\n",
        archiveReads.calls,archiveReads.borrowed,archiveReads.fallback,archiveReads.checked,archiveReads.different,
        archiveReads.bytes,archiveReads.ticks,u64(frequency.QuadPart));
    if (xr_archive_audio_mode==2 && (!archiveReads.checked || archiveReads.different)) stage_error=true;
    xr_archive_dds_detail(&archiveReads);
    r1_dds_ahead::Stats warm_exit;
    xr_dds_ahead_stats(&warm_exit);
    record("XCEL_DDS_AHEAD_EXIT stopped=%u resident=%u\n",warm_exit.stopped,warm_exit.resident_bytes);
    u64 compact_tail_end[compact_tail::Count];
    xr_compact_tail_snapshot(compact_tail_end);
    cell_shader_pair::Stats shader_end;
    xr_cell_shader_snapshot(shader_end);
    record("CORDON_CELL_SHADER_RESULT scopes=%I64u native=%I64u generated=%I64u repeated=%I64u skipped=%I64u checked=%I64u mismatch=%I64u native_ticks=%I64u generated_ticks=%I64u depth=%u\n",
        shader_end.scopes,shader_end.native,shader_end.generated,shader_end.repeated,shader_end.skipped,
        shader_end.checked,shader_end.mismatch,shader_end.native_ticks,shader_end.generated_ticks,shader_end.depth);
    cell_visual_lookup::Stats visual_lookup_end;
    xr_cell_visual_lookup_snapshot(visual_lookup_end);
    record("CORDON_VISUAL_LOOKUP_RESULT calls=%I64u dense=%I64u missing=%I64u checked=%I64u mismatch=%I64u capacity=%u entries=%u\n",
        visual_lookup_end.calls,visual_lookup_end.dense,visual_lookup_end.missing,
        visual_lookup_end.compared,visual_lookup_end.mismatches,visual_lookup_end.capacity,visual_lookup_end.entries);
    LevelGcSliceStats gc_session_origin = {};
    gc_slice_fields("CORDON_LUA_SLICE_RESULT","session",gc_session_origin);
    record("CORDON_COMPACT_TAIL_RESULT opened=%I64u headers=%I64u uploads=%I64u stock=%I64u checked=%I64u different=%I64u bytes=%I64u saved=%I64u\n",compact_tail_end[compact_tail::Opened],compact_tail_end[compact_tail::Headers],compact_tail_end[compact_tail::Uploaded],compact_tail_end[compact_tail::Stock],compact_tail_end[compact_tail::Checked],compact_tail_end[compact_tail::Different],compact_tail_end[compact_tail::Bytes],compact_tail_end[compact_tail::Saved]);
    record("CORDON_DDS_ARCHIVE_RESULT calls=%I64u borrowed=%I64u fallback=%I64u checked=%I64u different=%I64u bytes=%I64u ticks=%I64u hz=%I64u\n",
        archiveReads.calls,archiveReads.borrowed,archiveReads.fallback,archiveReads.checked,archiveReads.different,
        archiveReads.bytes,archiveReads.ticks,u64(frequency.QuadPart));
    if (xr_archive_dds_mode==3 && (!archiveReads.checked || archiveReads.different)) stage_error=true;
    if (xr_cordon_update_timing) {
        using namespace route_update_timing;
        const Samples<ActorEvent>& actor=*xr_cordon_actor_update_samples();
        const Samples<SwitchEvent>& alife=*xr_cordon_alife_switch_samples();
        record("CORDON_ROUTE_UPDATE_SAMPLES actor=%u alife=%u hz=%I64u\n",actor.count,alife.count,u64(frequency.QuadPart));
        for (u32 i=0;i<Kept && actor.longest[i].ticks;++i) {
            const ActorEvent& e=actor.longest[i];
            record("CORDON_ROUTE_ACTOR_UPDATE index=%u frame=%u object=%u elapsed_ms=%u ticks=%I64u setup=%I64u inventory=%I64u tasks=%I64u movement=%I64u contacts=%I64u base=%I64u tail=%I64u\n",
                i,e.frame,e.object,e.elapsed_ms,e.ticks,e.phase[Setup],e.phase[Inventory],e.phase[Tasks],
                e.phase[Movement],e.phase[Contacts],e.phase[Base],e.phase[Tail]);
        }
        for (u32 i=0;i<Kept && alife.longest[i].ticks;++i) {
            const SwitchEvent& e=alife.longest[i];
            record("CORDON_ROUTE_ALIFE_SWITCH index=%u frame=%u ticks=%I64u setup=%I64u visits=%u visit_ticks=%I64u longest_visit=%I64u object=%u\n",
                i,e.frame,e.ticks,e.setup,e.visits,e.visit_ticks,e.longest_visit,e.object);
        }
    }
    close_startup_log("STARTUP_LOG_EXIT_BEFORE_READY");
    if(startup_log_error)stage_error=true;
    g_temporary_stuff=NULL;const BOOL closed=CloseHandle(journal);journal=INVALID_HANDLE_VALUE;
    const bool passed=checks==22 && !failures && !overflow && !stage_error && closed;
    record("SESSION_PREVIEW_CYCLE_RESULT checks=%u failures=%u cycles=1 overflow=%u stage_error=%u main_return=%u\n",checks,failures,overflow?1:0,(stage_error||!closed)?1:0,passed?0:4);
    if(!write_trace())return 22;return passed?0:4;
}
