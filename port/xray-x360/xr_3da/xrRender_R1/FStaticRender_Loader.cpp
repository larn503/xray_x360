#ifdef _XBOX
#include "../../xbox360/runtime/render/compact_pch.h"
#else
#include "stdafx.h"
#endif
#include "../fbasicvisual.h"
#include "../fmesh.h"
#include "../xrLevel.h"
#include "../x_ray.h"
#include "../IGame_Persistent.h"
#include "../xrCore/stream_reader.h"
#ifdef _XBOX
#include "../IGame_Level.h"
#include "../xr_object.h"
#include "../xrCore/xr_level_geom_le.h"
#include "level_geom_xbox_decl.h"
#include "level_geom_xbox_payload.h"
#include "level_geom_xbox_upload.h"
#include "../../xbox360/runtime/session/open_map_cache.h"
extern "C" void xr_open_stream_policy(bool);
extern "C" bool geometry_window_state(CStreamReader*,u32*);
extern "C" unsigned geometry_window_fallbacks();

static bool geometry_open_policy_first=true;
extern "C" void xr_cordon_geometry_open_policy_first(bool enable)
{
    geometry_open_policy_first=enable;
}

void xr_world_lod_begin();
void xr_world_lod_end();
extern "C" void geometry_load_sample(const char* phase,unsigned vbBytes,unsigned ibBytes);
#include "../../xbox360/runtime/session/mesh_range_store.h"
extern "C" unsigned geometry_range_limit();
extern "C" bool geometry_pin_indices();
extern "C" bool geometry_pin_vertices();
#include "../../xbox360/runtime/session/source_lookup.h"
extern "C" bool preview_source_lookup();
#include "../../xbox360/runtime/render/bank_layout.h"
extern "C" unsigned geometry_vertex_bank_parts();
extern "C" bool geometry_vertex_bank_mixed();
extern "C" bool geometry_record_bank_draws();
#include "../../xbox360/runtime/render/lod_window_xbox.h"
extern "C" bool xr_cordon_tree_index_windows();
extern "C" bool xr_cordon_pin_far_tree_indices();
static bool prefixEnabled;
static unsigned prefixCalls,shortCalls;
static unsigned __int64 prefixFull,prefixRequested;
extern "C" void xr_tree_index_span(unsigned full,unsigned offset,unsigned length,unsigned& first,unsigned& count)
{
    first=0;count=full;
    if(prefixEnabled) level_lod_index_span(full,offset,length,first,count);
    ++prefixCalls;
    if (count<full) ++shortCalls;
    prefixFull+=full;
    prefixRequested+=count;
}
#include "../../xbox360/runtime/session/mesh_pool.h"
#include "../../xbox360/runtime/session/reserve.h"
extern "C" bool preview_turn_reserve();
extern "C" void check_turn_pose();
extern "C" void turn_request(u32 id,u32 first,u32 vertices,u32 banks);
extern "C" unsigned preview_admission();
extern "C" unsigned preview_vertex_limit(unsigned normal);
extern "C" bool preview_pages();
#include "../../xbox360/runtime/session/tail.h"
extern "C" bool preview_keep_tail();
#include "../xrRender/FVisual.h"
#include "../xrRender/FTreeVisual.h"
#include "../../xbox360/runtime/render/group_reads.h"
#include "../../xbox360/runtime/render/group_timing.h"
extern "C" unsigned preview_victim_depth();
extern "C" unsigned geometry_turn_step();
extern "C" bool geometry_record_reads();
#include "../../xbox360/runtime/render/draw_trace.h"
#include "../../xbox360/runtime/render/reclaim_window.h"
#include "../../xbox360/runtime/session/transient.h"
#include "../../xbox360/runtime/session/recent.h"
extern "C" bool preview_resident_indices();
extern "C" bool preview_group_reads();
extern "C" bool preview_draw_lookup();
#include "../../xbox360/runtime/memory/read_batch.h"
#include "../../xbox360/runtime/spatial/spatial_bank_priority.h"
#include <set>
#include "../../xbox360/runtime/session/prepared_geometry_xbox.h"
static bool spatial_panorama_mode;
static bool spatial_panorama_index_base(u32 buffer, u32 first, u32 count, u32& base);
#include "level_vertex_cache_xbox.h"
#include "../xrRender/ogf_tree_lod_le.h"
#include "level_index_cache_xbox.h"
#include "../../xbox360/runtime/spatial/spatial_level_profile.inc"
#include "level_graph_storage_xbox.h"
#include "level_shader_table_xbox.h"
#include "../xrRender/ogf_header_le.h"
#include "../xrRender/ogf_geometry_le.h"
#include "../../xbox360/runtime/spatial/spatial_geometry_catalog.inc"
#include "../../xbox360/runtime/spatial/spatial_geometry_warm.inc"
#include "level_records_le.h"
#include "../../xbox360/runtime/render/resident_index_layout_xbox.h"
#include <set>
#include "../../xbox360/runtime/render/r1-dds-ahead.h"
#include "cell_geometry_cache_xbox.h"
#include "cell_geometry_menu_xbox.h"
#include "cell_geometry_pressure_xbox.h"

extern "C" void xr_atp_test_inactive_reserve(unsigned bytes)
{
    r1_cell_cache::inactive_memory_reserve = bytes;
}

extern "C" void xr_cell_visual_lookup_mode(unsigned value)
{
    r1_cell_cache::visual_lookup_mode = static_cast<cell_visual_lookup::Mode>(value);
}

extern "C" void xr_cell_visual_lookup_timing(bool enabled)
{
    r1_cell_cache::time_lookups = enabled;
}

extern "C" void xr_cell_visual_lookup_snapshot(cell_visual_lookup::Stats& out)
{
    out = r1_cell_cache::visual_lookup_stats;
}
#include "cell_geometry_build_xbox.h"

extern "C" void xr_cell_radial_fog_params(Fvector4& params)
{
    const xr_cell_geometry_binding& binding = xr_cell_geometry_xbox;
    params.set(0.f,0.f,0.f,0.f);
    if (binding.update && binding.radial_fog && !binding.diagnostic && r1_cell_cache::has_center)
        params.set(r1_cell_cache::player_x,r1_cell_cache::player_z,binding.fog_end,1.f/binding.fog_fade);
}

extern "C" void xr_cell_freeze(bool value)
{
    r1_cell_cache::frozen = value;
    Msg("XCEL_FREE enable=%u updates=%u reads=%u bytes=%I64u",unsigned(value),
        r1_cell_cache::updates,r1_cell_cache::loads,r1_cell_cache::bytes_read);
}

extern "C" void xr_cell_read_stats(u32* out)
{
    out[0] = r1_cell_cache::updates;
    out[1] = r1_cell_cache::loads;
    out[2] = r1_cell_cache::evictions;
    out[3] = r1_cell_cache::reuses;
    out[4] = r1_cell_cache::active_draws;
    out[5] = r1_cell_cache::green_draws;
}

extern "C" void xr_cell_read_fade(u32* out)
{
    out[0] = r1_cell_cache::shader_fades;
    out[1] = r1_cell_cache::unsupported_fades;
    out[2] = r1_cell_cache::appear_fades;
    out[3] = r1_cell_cache::distance_fades;
    out[4] = 0;
}

static bool open_cell_metadata(IReader& level, CStreamReader* geom)
{
    using namespace r1_cell_cache;
    if (!geom || !pApp || pApp->Level_Current >= pApp->Levels.size()) return false;
    CellProfile profile;
    string256 map;
    if (!read_profile(pApp->Levels[pApp->Level_Current].folder,map,profile)) return false;
    const u32 level_crc = level_identity(level);
    const u32 geom_crc = geometry_identity(*geom);
    char path[320];
    if (sprintf_s(path,sizeof(path),"game:\\data\\cells\\%s-%u.xcel",map,profile.side) < 0) return false;
    const bool reused = GetFileAttributesA(path) != DWORD(-1) && open(path,profile,level_crc,geom_crc);
    if (!reused) {
        close();
        CreateDirectoryA("game:\\data\\cells",NULL);
        Msg("XCEL_BUILD_BEGIN level=%s side=%u",map,profile.side);
        LARGE_INTEGER start, finish, frequency;
        QueryPerformanceFrequency(&frequency);
        QueryPerformanceCounter(&start);
        bool built;
        {
            CellPackBuilder builder(profile.side);
            built = builder.build(level,*geom,level_crc,geom_crc,path);
        }
        QueryPerformanceCounter(&finish);
        Msg("XCEL_BUILD_TIME level=%s ok=%u ms=%.3f",map,unsigned(built),
            frequency.QuadPart ? 1000.0*(finish.QuadPart-start.QuadPart)/frequency.QuadPart : 0.0);
        if (!built || !open(path,profile,level_crc,geom_crc)) {
            close();
            Msg("XCEL_FALLBACK level=%s reason=cache_unavailable",map);
            return false;
        }
    }
    Msg("XCEL_PROFILE level=%s source=%s cell=%u radius=%.2f visible=%.2f history=%u fog_end=%.2f fade=%.2f diagnostic=%u radial_fog=%u",
        map,reused ? "reopen" : "built",profile.side,profile.load_radius,profile.visible_radius,profile.history_mib,
        profile.fog_end,profile.fog_fade,unsigned(profile.diagnostic),unsigned(profile.radial_fog));
    xr_cell_geometry_xbox.diagnostic = profile.diagnostic;
    xr_cell_geometry_xbox.radial_fog = profile.radial_fog;
    xr_cell_geometry_xbox.fog_end = profile.fog_end;
    xr_cell_geometry_xbox.fog_fade = profile.fog_fade;
    index_residency::retainIndices = false;
    index_residency::warmSmall = false;
    vertex_residency::stream = geom->open_chunk(fsL_VB,32*1024);
    index_residency::stream = geom->open_chunk(fsL_IB,32*1024);
    if (!vertex_residency::stream || !index_residency::stream) {
        vertex_residency::close();
        index_residency::close();
        close();
        return false;
    }
    xr_level_vertices_xbox.source_bytes = vertex_residency::source_bytes;
    xr_level_indices_xbox.count = index_residency::count;
    xr_level_indices_xbox.read = index_residency::read;
    xr_cell_geometry_xbox.draw = r1_cell_cache::draw;
    xr_cell_geometry_xbox.update = r1_cell_cache::update_with_memory_reserve;
    xr_menu_cell_reclaim_xbox = &r1_cell_cache::reclaim_for_menu;
    return true;
}

extern "C" void xr_prepared_geometry_sample(u64* out)
{
    prepared_geometry::read_sample(out);
}

static bool cook_geometry_page(prepared_geometry::Kind kind, u32 id, u32 first, u32 count, BYTE* output)
{
    if (kind == prepared_geometry::vertices) {
        const vertex_residency::Source& source = vertex_residency::sources[id];
        const u32 bytes = count*source.stride;
        vertex_residency::stream->seek(source.position + first*source.stride);
        vertex_residency::stream->r(output, bytes);
        return xr_level_geom_xbox_convert_payload_le(output, bytes, count, source.stride,
            source.fields, source.fieldCount);
    }
    const index_residency::Source& source = index_residency::sources[id];
    index_residency::stream->seek(source.position + first*2);
    index_residency::stream->r(output, count*2);
    return true;
}

static bool open_prepared_geometry(prepared_geometry::Mode mode, u32 identity)
{
    for (u32 i = 0; i < vertex_residency::count; ++i) {
        const vertex_residency::Source& source = vertex_residency::sources[i];
        if (!prepared_geometry::add(prepared_geometry::vertices, source.count, source.stride))
            return false;
        identity = prepared_geometry::mix(identity, crc32(source.fields, source.fieldCount*sizeof(source.fields[0])));
    }
    for (u32 i = 0; i < index_residency::sources.size(); ++i)
        if (!prepared_geometry::add(prepared_geometry::indices, index_residency::sources[i].count, 2))
            return false;
    for (u32 i = 0; i < spatial_catalog_visuals; ++i) {
        const xr_cordon_spatial::Draw& draw = spatial_grid.draw(i);
        const u32 x = u32((draw.x_min+draw.x_max+16384.f)/128.f);
        const u32 z = u32((draw.z_min+draw.z_max+16384.f)/128.f);
        const u32 cell = (z << 16) | x;
        prepared_geometry::place_range(prepared_geometry::vertices, draw.vertices.buffer,
            draw.vertices.first, draw.vertices.count, cell);
        prepared_geometry::place_range(prepared_geometry::indices, draw.indices.buffer,
            draw.indices.first, draw.indices.count, cell);
    }
    return prepared_geometry::open(mode, identity, cook_geometry_page);
}

extern "C" bool cordon_mesh_pool_enabled();
extern "C" unsigned cordon_mesh_quantum();

// A-Life and its live actors share physical RAM with level geometry.
// Keep small levels resident. Large levels retain original mesh ranges and
// resolve visible draws through the existing Xbox vertex/index bank readers.
static bool open_alife_geometry(CStreamReader* geom)
{
    prefixEnabled=false;
    const SpatialLevelProfile* profile = xr_spatial_level_profile();
    if (!geom || (spatial_profile_managed() && !profile)) return false;
    if (!profile && strstr(Core.Params, "-r1_geometry_resident")) return false;
    const u32 position=geom->tell();
    const u32 vb=geom->find_chunk(fsL_VB);
    const u32 ib=geom->find_chunk(fsL_IB);
    geom->seek(position);
    const bool pressure = strstr(Core.Params, "-r1_spatial_pressure") != NULL;
    const u32 vertexBanks = profile ? profile->vertex_banks : pressure ? 5 : 7;
    const bool roomier = strstr(Core.Params, "-r1_spatial_budget24") != NULL;
    const u32 indexBanks = profile ? profile->index_banks : pressure ? 3 : roomier ? 5 : 4;
    const u32 budget=vertexBanks*vertex_residency::bankBytes+indexBanks*index_residency::bankIndices*sizeof(u16);
    if (!vb || !ib || u64(vb)+ib<=budget) return false;
    R_ASSERT2(!vertex_residency::stream && !index_residency::stream,"Geometry stream already owned");
    // Each child selects its window policy at open time. Later updates do not retag it.
    vertex_residency::stream=geom->open_chunk(fsL_VB,32*1024);
    if (geometry_open_policy_first) xr_open_stream_policy(true);
    index_residency::stream=geom->open_chunk(fsL_IB,32*1024);
    R_ASSERT2(vertex_residency::stream && index_residency::stream,"Level geometry stream missing");
    u32 vertex_window[7], index_window[7];
    const unsigned vertex_sparse=geometry_window_state(vertex_residency::stream,vertex_window) ? vertex_window[3] : 2u;
    const unsigned index_sparse=geometry_window_state(index_residency::stream,index_window) ? index_window[3] : 2u;
    Msg("CORDON_GEOMETRY_OPEN first=%u vertex_sparse=%u index_sparse=%u fallback=%u",
        geometry_open_policy_first ? 1u : 0u,vertex_sparse,index_sparse,geometry_window_fallbacks());
    const u32 parts=geometry_vertex_bank_parts();
    R_ASSERT2(parts==1 || parts==2 || parts==4,"Invalid vertex bank division");
    if (geometry_vertex_bank_mixed()) vertex_residency::layout.configure_mixed(vertex_residency::bankBytes,vertexBanks);
    else vertex_residency::layout.configure_parts(vertex_residency::bankBytes,vertexBanks,parts);
    R_ASSERT2(vertex_residency::layout.slots<=vertex_residency::slotLimit,"Vertex bank slot count exceeded");
    R_ASSERT2(vertex_residency::layout.allocated(vertex_residency::layout.slots)==vertexBanks*vertex_residency::bankBytes,
        "Vertex bank budget changed");
    draw_trace::open(vertex_residency::layout.slots,
        vertex_residency::layout.smallBytes,vertex_residency::layout.fullBytes);
    vertex_residency::growthLimit=vertex_residency::layout.slots;
    // The per-mesh allocator uses full-size banks. An allocation failure
    // leaves the standard bank allocator and its existing limits available.
    if (cordon_mesh_pool_enabled() && parts==1 && !geometry_vertex_bank_mixed()) {
        vertex_residency::meshPool=(vertex_residency::MeshCache*)VirtualAlloc(NULL,
            sizeof(vertex_residency::MeshCache),MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        if (vertex_residency::meshPool) vertex_residency::meshPool->configure(cordon_mesh_quantum());
        else
            Msg("R1_MESH_FALLBACK allocation=%u",sizeof(vertex_residency::MeshCache));
    }
    vertex_residency::spareBankEligible=vertex_residency::geometry_spare_bank_enabled() &&
        parts==1 && !geometry_vertex_bank_mixed() && !vertex_residency::meshPool;
    index_residency::growthLimit=indexBanks;
    index_residency::retainIndices=false;
    index_residency::warmSmall=false;
    prefixEnabled=xr_cordon_tree_index_windows();
    xr_level_vertices_xbox.source_bytes=vertex_residency::source_bytes;
    xr_level_vertices_xbox.resolve=vertex_residency::resolve;
    xr_level_indices_xbox.count=index_residency::count;
    xr_level_indices_xbox.read=index_residency::read;
    xr_level_indices_xbox.resolve=index_residency::resolve;
    Msg("ALIFE_GEOMETRY_BANKS vertex_bytes=%u index_bytes=%u vertex_banks=%u index_banks=%u budget_bytes=%u",
        vb,ib,vertexBanks,indexBanks,budget);
    return true;
}
#endif

#pragma warning(push)
#pragma warning(disable:4995)
#include <malloc.h>
#pragma warning(pop)

#ifdef _XBOX
extern void xr_clear_r1_sector_cache_xbox();
#endif
void CRender::level_Load(IReader *fs)
{
	R_ASSERT			(0!=g_pGameLevel);
	R_ASSERT			(!b_loaded);

#ifdef _XBOX
    xr_clear_r1_sector_cache_xbox();
    xr_world_lod_begin();
    // Begin
#else
	// Begin
#endif
	pApp->LoadBegin					();
	Device.Resources->DeferredLoad	(TRUE);
	IReader*						chunk;

	// Shaders
	g_pGamePersistent->LoadTitle		("st_loading_shaders");
	{
		chunk = fs->open_chunk		(fsL_SHADERS);
#ifdef _XBOX
		u32 count = 0;
		if (!chunk || !xr_r1_shader_table_begin(*chunk, &count)) {
			if (chunk) chunk->close();
			FATAL("Invalid level shader table"); return;
		}
		Shaders.resize(count);
		for (u32 i = 0; i != count; ++i) {
			xr_r1_shader_name name;
			if (!xr_r1_shader_table_name(*chunk, name)) {
				chunk->close();
				FATAL("Invalid level shader name"); return;
			}
			if (!name.reserved)
				Shaders[i] = Device.Resources->Create(name.shader, name.textures);
		}
#else
		R_ASSERT2					(chunk,"Level doesn't builded correctly.");
		u32 count = chunk->r_u32	();
		Shaders.resize				(count);
		for(u32 i=0; i<count; i++)	// skip first shader as "reserved" one
		{
			string512				n_sh,n_tlist;
			LPCSTR			n		= LPCSTR(chunk->pointer());
			chunk->skip_stringZ		();
			if (0==n[0])			continue;
			strcpy					(n_sh,n);
			LPSTR			delim	= strchr(n_sh,'/');
			*delim					= 0;
			strcpy					(n_tlist,delim+1);
			Shaders[i]				= Device.Resources->Create(n_sh,n_tlist);
		}
#endif
		chunk->close();
	}

	// Components

	L_Shadows					= xr_new<CLightShadows>		();
	L_Projector					= xr_new<CLightProjector>	();
	L_DB						= xr_new<CLight_DB>			();
	L_Glows						= xr_new<CGlowManager>		();
	Wallmarks					= xr_new<CWallmarksEngine>	();
	Details						= xr_new<CDetailManager>	();

	rmFar						();
	rmNormal					();

	marker						= 0;

	if	(!g_dedicated_server)	{
		// VB,IB,SWI
		g_pGamePersistent->LoadTitle("st_loading_geometry");
		CStreamReader				*geom = FS.rs_open	("$level$","level.geom");
#ifdef _XBOX
        const bool packed_cells = open_cell_metadata(*fs,geom);
        if (packed_cells) level_profile_active = false;
        else spatial_profile_load();
        const SpatialLevelProfile* profile = xr_spatial_level_profile();
        const prepared_geometry::Mode cacheMode = prepared_geometry::requested();
        const bool banked=packed_cells || open_alife_geometry(geom);
        const bool cacheRequested = !packed_cells && banked && profile && cacheMode != prepared_geometry::off &&
            pApp && pApp->Level_Current < pApp->Levels.size() &&
            !xr_strcmp(pApp->Levels[pApp->Level_Current].folder, "l01_escape\\");
        const u32 cacheIdentity = cacheRequested ?
            prepared_geometry::source_identity(*geom, FS.exist("$level$", "level.geom")) : 0;
        const SpatialRadii defaults = {96.f, 112.f, 128.f, 8.f};
        spatial_radii = defaults;
        if (profile && banked) {
            const SpatialRadii radii = {level_cell_inner ? level_cell_inner : profile->inner,
                                        profile->preload, profile->retain, profile->refresh};
            spatial_radii = radii;
        }
        xr_open_stream_policy(banked);
        geometry_load_sample("before",0,0);
            LoadBuffers(geom);
        u32 vbBytes=0,ibBytes=0;
        if(!banked){
            for(u32 i=0;i<VB.size();++i){
                D3DVERTEXBUFFER_DESC desc;
                if(!VB[i] || FAILED(VB[i]->GetDesc(&desc)))FATAL("Cannot measure resident vertex buffer");
                vbBytes+=desc.Size;
            }
            for(u32 i=0;i<IB.size();++i){
                D3DINDEXBUFFER_DESC desc;
                if(!IB[i] || FAILED(IB[i]->GetDesc(&desc)))FATAL("Cannot measure resident index buffer");
                ibBytes+=desc.Size;
            }
        }
        geometry_load_sample("buffers",vbBytes,ibBytes);
#else
        LoadBuffers(geom);
#endif
		LoadSWIs					(geom);
		FS.r_close					(geom);

		// Visuals
		g_pGamePersistent->LoadTitle("st_loading_spatial_db");
		chunk						= fs->open_chunk(fsL_VISUALS);
#ifdef _XBOX
        spatial_catalog_close();
        const bool legacy_catalog = strstr(Core.Params, "-r1_spatial_catalog") &&
            pApp && pApp->Level_Current < pApp->Levels.size() &&
            !xr_strcmp(pApp->Levels[pApp->Level_Current].folder, "l01_escape\\");
        spatial_catalog_active = !packed_cells && banked && (profile || legacy_catalog);
        spatial_catalog_valid = spatial_catalog_active;
        spatial_panorama_mode = spatial_catalog_active && (profile || strstr(Core.Params, "-r1_spatial_panorama"));
        LoadVisuals(chunk);
        spatial_catalog_finish();
        spatial_panorama_mode = spatial_panorama_mode && spatial_catalog_valid;
        spatial_warm_enabled = spatial_catalog_valid && (profile || strstr(Core.Params, "-r1_spatial_warm"));
        if (profile && !spatial_warm_enabled) {
            Msg("XBOX_SPATIAL_PROFILE inactive reason=%s", banked ? "invalid_catalog" : "geometry_resident");
            level_profile_active = false;
        }
        if (spatial_warm_enabled && strstr(Core.Params, "-r1_spatial_timeslice")) {
            LARGE_INTEGER frequency;
            if (QueryPerformanceFrequency(&frequency) && frequency.QuadPart >= 500)
                spatial_warm_slice_ticks = frequency.QuadPart / 500;
        }
        if (banked && !packed_cells) {
            index_residency::finish_validation();
            if (prefixEnabled && xr_cordon_pin_far_tree_indices()) index_residency::install_far_trees();
        }
        if (cacheRequested && (!spatial_catalog_valid || !open_prepared_geometry(cacheMode, cacheIdentity))) {
            Msg("R1_PREPARED_FALLBACK requested=%s action=archive", prepared_geometry::mode_name(cacheMode));
            prepared_geometry::close();
        }
        geometry_load_sample("visuals",vbBytes,ibBytes);
#else
		LoadVisuals					(chunk);
#endif
		chunk->close				();

		// Details
		g_pGamePersistent->LoadTitle("st_loading_details");
		Details->Load				();
	}
	
	// Sectors
	g_pGamePersistent->LoadTitle("st_loading_sectors_portals");
	LoadSectors					(fs);

	// HOM
	HOM.Load					();

	// Lights
	//pApp->LoadTitle				("Loading lights...");
	LoadLights					(fs);

	// End
	pApp->LoadEnd				();
	b_loaded					= TRUE	;
}

void CRender::level_Unload		()
{
	if (0==g_pGameLevel)		return;
	if (!b_loaded)				return;

#ifdef _XBOX
    xr_clear_r1_sector_cache_xbox();
    xr_world_lod_end();
    u32							I;
#else
	u32							I;
#endif

	// HOM
	HOM.Unload					();

	//*** Details
	Details->Unload				();

	//*** Sectors
	// 1.
	xr_delete					(rmPortals);
	pLastSector					= 0;
	vLastCameraPos.set			(flt_max,flt_max,flt_max);
	uLastLTRACK					= 0;

	// 2.
	for (I=0; I<Sectors.size(); I++)	xr_delete(Sectors[I]);
	Sectors.clear_and_free		();
	// 3.
	for (I=0; I<Portals.size(); I++)	xr_delete(Portals[I]);
	Portals.clear_and_free		();

	//*** Lights
	L_Glows->Unload				();
	L_DB->Unload				();

#ifdef _XBOX
    xr_menu_cell_reclaim_xbox = NULL;
    r1_cell_cache::close();
#endif
	//*** Visuals
	for (I=0; I<Visuals.size(); I++)	{
		Visuals[I]->Release();
		xr_delete(Visuals[I]);
	}
	Visuals.clear_and_free		();

	//*** SWI
	for (I=0; I<SWIs.size();I++)xr_free	(SWIs[I].sw);
	SWIs.clear					();

#ifdef _XBOX
    if (strstr(Core.Params,"-level_preview")) {
        const size_t live=xr_r1_dlmalloc_used_bytes();
        const size_t footprint=xr_r1_dlmalloc_footprint();
        xr_release_level_graph_xbox(*this);
        xr_r1_dlmalloc_trim(0);
        Msg("R1_LEVEL_GRAPH_RELEASE live=%u after=%u footprint=%u after_footprint=%u",
            (u32)live,(u32)xr_r1_dlmalloc_used_bytes(),(u32)footprint,(u32)xr_r1_dlmalloc_footprint());
    }
    spatial_warm_close();
    prepared_geometry::close();
    spatial_catalog_close();
    level_profile_active = false;
    vertex_residency::close();
    index_residency::close();
    xr_open_stream_policy(false);
#endif
	//*** VB/IB
	for (I=0; I<VB.size(); I++)	_RELEASE(VB[I]);
	for (I=0; I<IB.size(); I++)	_RELEASE(IB[I]);
	DCL.clear_and_free			();
	VB.clear_and_free			();
	IB.clear_and_free			();

	//*** Components
	xr_delete					(Details);
	xr_delete					(Wallmarks);
	xr_delete					(L_Glows);
	xr_delete					(L_DB);
	xr_delete					(L_Projector);
	xr_delete					(L_Shadows);

	//*** Shaders
	Shaders.clear_and_free		();

	//. dbg
#ifdef DEBUG
	// Device.Resources->_DumpMemoryUsage	();
	Device.Resources->DBG_VerifyGeoms	();
	Device.Resources->DBG_VerifyTextures();
#endif
	b_loaded					= FALSE;
}

void CRender::LoadBuffers	(CStreamReader *base_fs)
{
	Device.Resources->Evict	();
	u32	dwUsage				= D3DUSAGE_WRITEONLY | (HW.Caps.geometry.bSoftware?D3DUSAGE_SOFTWAREPROCESSING:0);
#ifdef _XBOX
	if (!xr_level_geom_xbox_upload(base_fs, HW.pDevice, dwUsage,
		fsL_VB, fsL_IB, DCL, VB, IB, vertex_residency::stream ? vertex_residency::remember : 0,
        index_residency::stream ? index_residency::remember : 0)) {
		FATAL("Invalid level.geom GPU buffers");
	}
	return;
#else

	// Vertex buffers
	if (base_fs->find_chunk(fsL_VB))
	{
		// Use DX9-style declarators
		CStreamReader			*fs	= base_fs->open_chunk(fsL_VB);
		if (!fs) { FATAL("Missing level.geom vertex-buffer chunk"); return; }
		u32 count;
#ifdef _XBOX
		if (!xr_level_geom_read_count_le(*fs, 20, &count)) {
			FATAL("Invalid level.geom vertex-buffer count"); return;
		}
#else
		count				= fs->r_u32();
#endif
		DCL.resize				(count);
		VB.resize				(count);
		for (u32 i=0; i<count; i++)
		{
			// decl
#ifdef _XBOX
			D3DVERTEXELEMENT9 dcl[MAXD3DDECLLENGTH+1];
			xr_level_geom_decl pc_fields[MAXD3DDECLLENGTH+1];
			u32 dcl_len = 0;
			for (; dcl_len < MAXD3DDECLLENGTH+1; ++dcl_len) {
				xr_level_geom_decl field;
				if (!xr_level_geom_read_decl_le(*fs, &field)) {
					FATAL("Truncated level.geom vertex declaration"); return;
				}
				if (!xr_level_geom_xbox_decl(field, &dcl[dcl_len])) {
					FATAL("Unsupported level.geom vertex declaration"); return;
				}
				pc_fields[dcl_len] = field;
				if (field.stream == 0xFF) { ++dcl_len; break; }
			}
			if (dcl_len > MAXD3DDECLLENGTH+1 || dcl[dcl_len-1].Stream != 0xFF ||
				dcl[dcl_len-1].Type != D3DDECLTYPE_UNUSED) {
				FATAL("Unterminated level.geom vertex declaration"); return;
			}
			DCL[i].resize(dcl_len);
			CopyMemory(DCL[i].begin(), dcl, dcl_len*sizeof(D3DVERTEXELEMENT9));
#else

//			D3DVERTEXELEMENT9	*dcl = (D3DVERTEXELEMENT9*) fs->pointer();
			u32					buffer_size = (MAXD3DDECLLENGTH+1)*sizeof(D3DVERTEXELEMENT9);
			D3DVERTEXELEMENT9	*dcl = (D3DVERTEXELEMENT9*)_alloca(buffer_size);
			fs->r				(dcl,buffer_size);
			fs->advance			(-(int)buffer_size);

			u32 dcl_len			= D3DXGetDeclLength		(dcl)+1;

			DCL[i].resize		(dcl_len);
			fs->r				(DCL[i].begin(),dcl_len*sizeof(D3DVERTEXELEMENT9));
			//.????????? remove T&B from DCL[]
#endif

			// count, size
			u32 vCount;
#ifdef _XBOX
			if (!xr_level_geom_read_u32_le(*fs, &vCount)) {
				FATAL("Truncated level.geom vertex count"); return;
			}
#else
			vCount			= fs->r_u32	();
#endif
			u32 vSize			= D3DXGetDeclVertexSize	(dcl,0);
#ifdef _XBOX
			if (!vSize || vCount > fs->elapsed()/vSize ||
				!xr_level_geom_xbox_payload_layout(pc_fields, dcl_len-1, vSize)) {
				FATAL("Invalid level.geom vertex payload length"); return;
			}
#endif
			Msg	("* [Loading VB] %d verts, %d Kb",vCount,(vCount*vSize)/1024);

			// Create and fill
			BYTE*	pData		= 0;
			R_CHK				(HW.pDevice->CreateVertexBuffer(vCount*vSize,dwUsage,0,D3DPOOL_MANAGED,&VB[i],0));
			R_CHK				(VB[i]->Lock(0,0,(void**)&pData,0));
			fs->r				(pData,vCount*vSize);
#ifdef _XBOX
			if (!xr_level_geom_xbox_convert_payload_le(pData, vCount*vSize,
				vCount, vSize, pc_fields, dcl_len-1)) {
				VB[i]->Unlock();
				FATAL("Unsupported level.geom vertex payload"); return;
			}
#endif
//			CopyMemory			(pData,fs->pointer(),vCount*vSize);	//.???? copy while skip T&B
			VB[i]->Unlock		();

//			fs->advance			(vCount*vSize);
		}
		fs->close				();
	} else {
		FATAL					("DX7-style FVFs unsupported");
	}

	// Index buffers
	if (base_fs->find_chunk(fsL_IB))
	{
		CStreamReader			*fs	= base_fs->open_chunk(fsL_IB);
		if (!fs) { FATAL("Missing level.geom index-buffer chunk"); return; }
		u32 count;
#ifdef _XBOX
		if (!xr_level_geom_read_count_le(*fs, 4, &count)) {
			FATAL("Invalid level.geom index-buffer count"); return;
		}
#else
		count				= fs->r_u32();
#endif
		IB.resize				(count);
		for (u32 i=0; i<count; i++)
		{
			u32 iCount;
#ifdef _XBOX
			if (!xr_level_geom_read_count_le(*fs, 2, &iCount)) {
				FATAL("Invalid level.geom index payload length"); return;
			}
#else
			iCount		= fs->r_u32	();
#endif
			Msg("* [Loading IB] %d indices, %d Kb",iCount,(iCount*2)/1024);

			// Create and fill
			BYTE*	pData		= 0;
#ifdef _XBOX
			R_CHK				(HW.pDevice->CreateIndexBuffer(iCount*2,dwUsage,D3DFMT_LE_INDEX16,D3DPOOL_MANAGED,&IB[i],0));
#else
			R_CHK				(HW.pDevice->CreateIndexBuffer(iCount*2,dwUsage,D3DFMT_INDEX16,D3DPOOL_MANAGED,&IB[i],0));
#endif
			R_CHK				(IB[i]->Lock(0,0,(void**)&pData,0));
//			CopyMemory			(pData,fs->pointer(),iCount*2);
			fs->r				(pData,iCount*2);
			IB[i]->Unlock		();

//			fs->advance			(iCount*2);
		}
		fs->close				();
	}
#endif
}

void CRender::LoadVisuals(IReader *fs)
{
	IReader*		chunk	= 0;
	u32				index	= 0;
	IRender_Visual*	V		= 0;
	ogf_header		H;

#ifdef _XBOX
    LARGE_INTEGER start, beginLookup, endLookup, finish, hz;
    QueryPerformanceFrequency(&hz);
    QueryPerformanceCounter(&start);
    const bool diagnosticLegacy = strstr(Core.Params,"-r1_visual_chunk_legacy") != NULL;
    fs->rewind();
    const bool ordered = !diagnosticLegacy &&
        xr_dense_chunk_directory_le(static_cast<const unsigned char*>(fs->pointer()),fs->length());
    u32 physicalId=0;
    u64 lookupTicks=0;
    u32 signature=2166136261u;
    ResidentIndexLayout layout;
    unsigned saved=index_residency::stream ? 0 : layout.prepare(*fs,IB);
    Msg("R1_RESIDENT_INDEX_SHARED bytes=%u",saved);
    const bool pinFarTrees=index_residency::stream && prefixEnabled && xr_cordon_pin_far_tree_indices();
    for (;;) {
        QueryPerformanceCounter(&beginLookup);
        chunk=ordered ? fs->open_chunk_iterator(physicalId,chunk) : fs->open_chunk(index);
        QueryPerformanceCounter(&endLookup);
        lookupTicks+=endLookup.QuadPart-beginLookup.QuadPart;
        if (!chunk) break;
        signature=(signature ^ u32(chunk->length()))*16777619u;
		index_residency::visual=index;
		xr_ogf_header_fields header;
		if (!xr_ogf_read_header_le(*chunk, &header)) {
			chunk->close();
			FATAL("Invalid level visual header"); return;
		}
		        H.type = header.type;
        signature=(signature ^ u32(H.type))*16777619u;
#else
    while ((chunk=fs->open_chunk(index))!=0)
	{
		chunk->r_chunk_safe			(OGF_HEADER,&H,sizeof(H));
#endif
		V = Models->Instance_Create	(H.type);
#ifdef _XBOX
        layout.load(V,index,chunk);
        if (xr_cell_geometry_xbox.draw) {
            const bool drawable = H.type == MT_NORMAL || H.type == MT_PROGRESSIVE ||
                H.type == MT_TREE_ST || H.type == MT_TREE_PM;
            if (!r1_cell_cache::register_visual(V,index,drawable)) FATAL("XCEL visual directory mismatch");
        }
        spatial_catalog_add(*chunk, header);
        if (pinFarTrees && H.type==MT_TREE_PM) index_residency::collect_far_tree(*chunk,IB,SWIs);
#else
		V->Load						(0,chunk,0);
#endif
		Visuals.push_back			(V);

#ifdef _XBOX
        if (!ordered) chunk->close();
#else
		chunk->close();
#endif
		index++;
	}
#ifdef _XBOX
    QueryPerformanceCounter(&finish);
    const double msPerTick=1000.0/double(hz.QuadPart);
    Msg("R1_VISUAL_LOADING ordered=%u count=%u signature=%08x lookup_ms=%.3f total_ms=%.3f",
        u32(ordered),index,signature,double(lookupTicks)*msPerTick,
        double(finish.QuadPart-start.QuadPart)*msPerTick);
    if (xr_cell_geometry_xbox.draw && index+1 != r1_cell_cache::visual_starts.size())
        FATAL("XCEL visual count mismatch");
#endif
}

void CRender::LoadLights(IReader *fs)
{
	// lights
	L_DB->Load		(fs);

	// glows
	IReader			*chunk = fs->open_chunk(fsL_GLOWS);
	R_ASSERT		(chunk && "Can't find glows");
	L_Glows->Load	(chunk);
	chunk->close	();
}

struct b_portal
{
	u16				sector_front;
	u16				sector_back;
	svector<Fvector,6>	vertices;
};

void CRender::LoadSectors(IReader* fs)
{
#ifdef _XBOX
    XrR1LevelRecords::SectorCounts native_counts;
    R_ASSERT2(XrR1LevelRecords::sectors(*fs,u32(Visuals.size()),!g_dedicated_server,native_counts),"Invalid native level sector/portal records");
    u32 count=native_counts.portals;
#else
	// allocate memory for portals
	u32 size = fs->find_chunk(fsL_PORTALS); 
	R_ASSERT(0==size%sizeof(b_portal));
	u32 count = size/sizeof(b_portal);
#endif
	Portals.resize	(count);
	for (u32 c=0; c<count; c++)
		Portals[c]	= xr_new<CPortal> ();

	// load sectors
	IReader* S = fs->open_chunk(fsL_SECTORS);
	for (u32 i=0; ; i++)
	{
		IReader* P = S->open_chunk(i);
		if (0==P) break;

		CSector* __S		= xr_new<CSector> ();
		__S->load			(*P);
		Sectors.push_back	(__S);

		P->close();
	}
	S->close();

	// load portals
	if (count) 
	{
		u32	i;
		CDB::Collector	CL;
		fs->find_chunk	(fsL_PORTALS);
		for (i=0; i<count; i++)
		{
#ifdef _XBOX
            u8 record[80];fs->r(record,sizeof(record));xr_r1_portal_fields fields;
            R_ASSERT2(xr_r1_decode_portal_le(record,sizeof(record),u32(Sectors.size()),&fields),"Invalid native portal fields");
            Fvector vertices[6];for(u32 v=0;v<fields.count;++v)vertices[v].set(fields.vertices[v][0],fields.vertices[v][1],fields.vertices[v][2]);
            CPortal* __P=(CPortal*)Portals[i];
            __P->Setup(vertices,fields.count,(CSector*)getSector(fields.front),(CSector*)getSector(fields.back));
            for(u32 j=2;j<fields.count;++j)CL.add_face_packed_D(vertices[0],vertices[j-1],vertices[j],u32(i));
#else
			b_portal	P;
			fs->r		(&P,sizeof(P));
			CPortal*	__P	= (CPortal*)Portals[i];
			__P->Setup	(P.vertices.begin(),P.vertices.size(),
				(CSector*)getSector(P.sector_front),
				(CSector*)getSector(P.sector_back));
			for (u32 j=2; j<P.vertices.size(); j++)
				CL.add_face_packed_D	( P.vertices[0],P.vertices[j-1],P.vertices[j], u32(i) );
#endif
		}
		if (CL.getTS()<2)
		{
			Fvector		v1,v2,v3;
			v1.set		(-20000.f,-20000.f,-20000.f);
			v2.set		(-20001.f,-20001.f,-20001.f);
			v3.set		(-20002.f,-20002.f,-20002.f);
			CL.add_face_packed_D		( v1,v2,v3, 0 );
		}

		// build portal model
		rmPortals = xr_new	<CDB::MODEL> ();
		rmPortals->build	(CL.getV(),int(CL.getVS()),CL.getT(),int(CL.getTS()));
	} else {
		rmPortals = 0;
	}

	// debug
	//	for (int d=0; d<Sectors.size(); d++)
	//		Sectors[d]->DebugDump	();

	pLastSector = 0;
}

void CRender::LoadSWIs(CStreamReader* base_fs)
{
	// allocate memory for portals
	if (base_fs->find_chunk(fsL_SWIS)){
		CStreamReader		*fs = base_fs->open_chunk(fsL_SWIS);
		if (!fs) { FATAL("Missing level.geom slide-window chunk"); return; }
		u32 item_count;
#ifdef _XBOX
		if (!xr_level_geom_read_count_le(*fs, 20, &item_count)) {
			FATAL("Invalid level.geom slide-window item count"); return;
		}
#else
		item_count		= fs->r_u32();
#endif

		xr_vector<FSlideWindowItem>::iterator it	= SWIs.begin();
		xr_vector<FSlideWindowItem>::iterator it_e	= SWIs.end();

		for(;it!=it_e;++it)
			xr_free( (*it).sw );

		SWIs.clear_not_free();

		SWIs.resize			(item_count);
		for (u32 c=0; c<item_count; c++){
			FSlideWindowItem& swi = SWIs[c];
#ifdef _XBOX
			for (u32 r=0; r<4; ++r)
				if (!xr_level_geom_read_u32_le(*fs, &swi.reserved[r])) {
					FATAL("Truncated level.geom slide-window header"); return;
				}
			if (!xr_level_geom_read_count_le(*fs, 8, &swi.count)) {
				FATAL("Invalid level.geom slide-window count"); return;
			}
			VERIFY(NULL==swi.sw);
			swi.sw = xr_alloc<FSlideWindow>(swi.count);
			for (u32 w=0; w<swi.count; ++w) {
				xr_level_geom_slide_window field;
				if (!xr_level_geom_read_slide_window_le(*fs, &field)) {
					FATAL("Truncated level.geom slide window"); return;
				}
				swi.sw[w].offset = field.offset;
				swi.sw[w].num_tris = field.num_tris;
				swi.sw[w].num_verts = field.num_verts;
			}
#else
			swi.reserved[0]	= fs->r_u32();	
			swi.reserved[1]	= fs->r_u32();	
			swi.reserved[2]	= fs->r_u32();	
			swi.reserved[3]	= fs->r_u32();	
			swi.count		= fs->r_u32();	
			VERIFY			(NULL==swi.sw);
			swi.sw			= xr_alloc<FSlideWindow> (swi.count);
			fs->r			(swi.sw,sizeof(FSlideWindow)*swi.count);
#endif
		}

		fs->close			();
	}
}
