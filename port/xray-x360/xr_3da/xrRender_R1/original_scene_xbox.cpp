#include "stdafx.h"
#include "original_scene_xbox.h"
#include "original_queries_xbox.h"
#include "../xr_collide_defs.h"
#include "GlowManager.h"
#include "static_spatial_services_xbox.h"
#include "original_material_pipeline_xbox.h"
#include "../FHierrarhyVisual.h"
#include "../Frustum.h"
#include "../xrRender/FVisual.h"
#include "../xrRender/FProgressive.h"
#include "../xrRender/ogf_header_le.h"
#include "../xrRender/ogf_geometry_xbox.h"
#include "../xrRender/ogf_children_le.h"
#include "../xrRender/ogf_swi_le.h"
#include "../xrRender/sector_root_le.h"
#include "../xrRender/r__sector.h"
#include "../xrLevel.h"
#include "../../xrCore/stream_reader.h"
#include "../../xrCore/xr_chunk_header.h"
#include "level_geom_xbox_upload.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
namespace {
    bool table_count(IReader& reader,bool consecutive,unsigned& count) {
        reader.rewind();const u8* bytes=static_cast<const u8*>(reader.pointer());
        unsigned at=0;count=0;xr_vector<unsigned> ids;
        while (at<reader.length()) {
            xr_chunk_header header;
            if (count==4096 || !xr_decode_chunk_header(bytes+at,reader.length()-at,&header) ||
                (header.raw_id&CFS_CompressMark) || (consecutive && header.raw_id!=count)) return false;
            for (unsigned i=0;i<ids.size();++i) if (ids[i]==header.raw_id) return false;
            ids.push_back(header.raw_id);at+=8+header.size;++count;
        }
        return true;
    }
    void mark_reachable(IRender_Visual* visual,const xr_vector<IRender_Visual*>& visuals,xr_vector<unsigned>& visits) {
        unsigned id=visuals.size();
        for (unsigned i=0;i<visuals.size();++i) if (visuals[i]==visual) { id=i;break; }
        R_ASSERT(id<visits.size());++visits[id];
        if (visual->Type==MT_HIERRARHY) {
            FHierrarhyVisual* hierarchy=static_cast<FHierrarhyVisual*>(visual);
            for (unsigned i=0;i<hierarchy->children.size();++i) mark_reachable(hierarchy->children[i],visuals,visits);
        }
    }
    bool spatial_front_to_back(ISpatial* a,ISpatial* b) {
        const float d1=Device.vCameraPosition.distance_to_sqr(a->spatial.sphere.P);
        const float d2=Device.vCameraPosition.distance_to_sqr(b->spatial.sphere.P);
        return d1<d2;
    }
    void visible_leaves(IRender_Visual* visual,CFrustum& frustum,xr_vector<IRender_Visual*>& result) {
        if (!frustum.testSphere_dirty(visual->vis.sphere.P,visual->vis.sphere.R)) return;
        if (visual->Type==MT_HIERRARHY) {
            FHierrarhyVisual* hierarchy=static_cast<FHierrarhyVisual*>(visual);
            for (unsigned i=0;i<hierarchy->children.size();++i) visible_leaves(hierarchy->children[i],frustum,result);
        } else result.push_back(visual);
    }
}

xrR1OriginalScene::xrR1OriginalScene() : normal_count(0),hierarchy_count(0),progressive_count(0),
    links(0),windows(0),portal_count(0),glow_count(0),failure(NULL),loaded(false),queries(NULL),last_sector(NULL),last_near_hits(0),glow_manager(NULL),spatial_space(NULL),glow_drawing(false) {}
xrR1OriginalScene::~xrR1OriginalScene() { shutdown(); }
bool xrR1OriginalScene::initialize(IDirect3DDevice9* device,unsigned width,unsigned height)
{
    return context.initialize(device,width,height,false);
}

bool xrR1OriginalScene::load()
{
    if (!context.resource_manager() || loaded || !context.scene_assets().Visuals.empty()) { failure="original_load_state";return false; }
    IReader* level=FS.r_open("$level$","level");
    IReader* library=FS.r_open("$scene_data$","shaders.xr");
    IReader *objects=NULL,*sectors=NULL,*portals=NULL;
    CStreamReader* geometry=NULL;
    xrR1StaticAssets& assets=context.scene_assets();
    bool valid=false;
    do {
        unsigned count=0;
        if (!level || !library || !table_count(*level,false,count)) { failure="original_level_chunks";break; }
        u8 header[4];
        if (!level->r_chunk_safe(fsL_HEADER,header,4) || xr_read_le16(header)!=XRCL_PRODUCTION_VERSION) { failure="original_level_header";break; }
        if (!xr_r1_create_original_scene_materials(*context.resource_manager(),*level,*library,environment,assets.Shaders)) { failure="original_materials";break; }
        geometry=FS.rs_open("$level$","level.geom");
        if (!xr_level_geom_xbox_upload(geometry,HW.pDevice,D3DUSAGE_WRITEONLY,fsL_VB,fsL_IB,assets.DCL,assets.VB,assets.IB)) {
            failure="original_geometry_upload";break;
        }
        unsigned vertex_total=0,index_total=0;bool integrity_good=true;
        for (unsigned i=0;i<assets.VB.size();++i) {
            D3DVERTEXBUFFER_DESC desc;CHK_DX(assets.VB[i]->GetDesc(&desc));
            vertex_total+=desc.Size/D3DXGetDeclVertexSize(assets.DCL[i].begin(),0);
        }
        for (unsigned i=0;i<assets.IB.size();++i) {
            D3DINDEXBUFFER_DESC desc;CHK_DX(assets.IB[i]->GetDesc(&desc));index_total+=desc.Size/2;
            void* bytes=NULL;CHK_DX(assets.IB[i]->Lock(0,0,&bytes,D3DLOCK_READONLY));
            if (!bytes) { failure="original_index_integrity_lock";integrity_good=false;break; }
            Msg("R1_ORIGINAL_INDEX_INTEGRITY bank=%u bytes=%u crc=%08x",i,desc.Size,crc32(bytes,desc.Size));
            CHK_DX(assets.IB[i]->Unlock());
        }
        if (!integrity_good) break;
        Msg("R1_ORIGINAL_GEOMETRY_READY vb=%u ib=%u vertices=%u indices=%u",assets.VB.size(),assets.IB.size(),vertex_total,index_total);
        objects=level->open_chunk(fsL_VISUALS);
        unsigned object_count=0;
        if (!objects || !table_count(*objects,true,object_count) || !object_count) { failure="original_visual_chunks";break; }
        bool good=true;lod0_triangles.resize(object_count);
        for (unsigned i=0;i<object_count;++i) {
            IReader* object=objects->open_chunk(i);
            xr_ogf_header_fields fields;unsigned object_chunks=0;
            good=object && table_count(*object,false,object_chunks) && xr_ogf_read_header_le(*object,&fields) &&
                fields.shader<assets.Shaders.size();
            IRender_Visual* visual=NULL;
            if (good && fields.type==MT_HIERRARHY) {
                IReader* children=object->open_chunk(OGF_CHILDREN_L);unsigned child_count=0;
                good=children && xr_ogf_children_validate_le(static_cast<const u8*>(children->pointer()),children->length(),i,&child_count);
                if (children) children->close();
                if (good) { visual=xr_new<FHierrarhyVisual>();++hierarchy_count;links+=child_count;lod0_triangles[i]=0; }
            } else if (good && (fields.type==MT_NORMAL || fields.type==MT_PROGRESSIVE)) {
                xr_ogf_geometry_fields mesh;
                good=fields.shader && assets.Shaders[fields.shader] && xr_ogf_read_geometry_le(*object,&mesh) &&
                    xr_ogf_geometry_buffers_valid(mesh,assets.DCL,assets.VB,assets.IB);
                if (good) {
                    lod0_triangles[i]=mesh.index_count/3;
                    if (fields.type==MT_NORMAL) { visual=xr_new<Fvisual>();++normal_count; }
                    else {
                        IReader* swi=object->open_chunk(OGF_SWIDATA);unsigned records=0;
                        good=swi && xr_ogf_swi_validate_le(static_cast<const u8*>(swi->pointer()),swi->length(),mesh.vertex_count,mesh.index_count,&records);
                        if (good) {
                            xr_swi_window_fields first;xr_ogf_swi_window_le(static_cast<const u8*>(swi->pointer()),swi->length(),0,&first);
                            lod0_triangles[i]=first.triangles;windows+=records;
                        }
                        if (swi) swi->close();
                        if (good) { visual=xr_new<FProgressive>();++progressive_count; }
                    }
                }
            } else good=false;
            if (good) {
                Msg("R1_ORIGINAL_VISUAL_LOAD index=%u type=%u",i,unsigned(fields.type));
                visual->Load("original_static",object,0);assets.Visuals.push_back(visual);
            }
            if (object) object->close();
            if (!good) { failure="original_visual_metadata";break; }
        }
        if (!good) break;
        portals=xr_r1_open_chunk_allow_empty(*level,fsL_PORTALS);
        good=portals && portals->length()%80==0;
        if (good) portal_count=portals->length()/80;
        sectors=level->open_chunk(fsL_SECTORS);unsigned sector_count=0;
        good=good && sectors && table_count(*sectors,true,sector_count) && sector_count>0;
        if (!good) { failure="original_sector_chunks";break; }
        xr_vector<xr_r1_portal_fields> portal_fields(portal_count);
        const u8* portal_bytes=static_cast<const u8*>(portals->pointer());
        for (unsigned i=0;i<portal_count;++i) {
            if (!xr_r1_decode_portal_le(portal_bytes+80*i,80,sector_count,&portal_fields[i])) { good=false;break; }
            const xr_r1_portal_fields& field=portal_fields[i];
            unsigned triangles=0;
            for (unsigned j=2;j<field.count;++j) {
                Fvector a,b,c,normal;a.set(field.vertices[0][0],field.vertices[0][1],field.vertices[0][2]);
                b.set(field.vertices[j-1][0],field.vertices[j-1][1],field.vertices[j-1][2]);
                c.set(field.vertices[j][0],field.vertices[j][1],field.vertices[j][2]);
                normal.mknormal_non_normalized(a,b,c);if (normal.magnitude()>EPS_S) ++triangles;
            }
            if (!triangles) { good=false;break; }
        }
        if (!good) { failure="original_portal_fields";break; }
        assets.Portals.resize(portal_count);
        for (unsigned i=0;i<portal_count;++i) assets.Portals[i]=xr_new<CPortal>();
        roots.resize(sector_count);
        xr_vector<unsigned> portal_references(portal_count,0);unsigned reference_total=0;
        for (unsigned i=0;i<sector_count;++i) {
            IReader* sector=sectors->open_chunk(i);
            good=sector && xr_r1_sector_root_le(*sector,portal_count,object_count,true,&roots[i]);
            IReader* refs=good?xr_r1_open_chunk_allow_empty(*sector,fsP_Portals):NULL;
            if (!refs) good=false;
            if (good) {
                const u8* bytes=static_cast<const u8*>(refs->pointer());
                for (unsigned j=0;j<unsigned(refs->length())/2;++j) {
                    const unsigned id=xr_read_le16(bytes+2*j);
                    if (portal_fields[id].front!=i && portal_fields[id].back!=i) { good=false;break; }
                    for (unsigned k=0;k<j;++k) if (id==xr_read_le16(bytes+2*k)) good=false;
                    if (!good) break;
                    ++portal_references[id];++reference_total;
                }
            }
            if (refs) refs->close();
            if (good) {
                CSector* node=xr_new<CSector>();node->load(*sector);node->r_marker=0xFFFFFFFFu;
                assets.Sectors.push_back(node);
                good=node->root()==assets.Visuals[roots[i]];
            }
            if (sector) sector->close();
            if (!good) break;
        }
        if (!good) { failure="original_sector_references";break; }
        for (unsigned i=0;i<portal_count;++i) {
            if (portal_references[i]!=2) { good=false;break; }
            Fvector vertices[6];const xr_r1_portal_fields& field=portal_fields[i];
            for (unsigned j=0;j<field.count;++j) vertices[j].set(field.vertices[j][0],field.vertices[j][1],field.vertices[j][2]);
            assets.Portals[i]->Setup(vertices,field.count,assets.Sectors[field.front],assets.Sectors[field.back]);
        }
        if (!good) { failure="original_portal_sector_reciprocity";break; }
        Msg("R1_ORIGINAL_SECTORS_READY sectors=%u portals=%u references=%u loader=CSector_load setup=CPortal_Setup",
            assets.Sectors.size(),assets.Portals.size(),reference_total);
        xr_vector<unsigned> visits(object_count,0);
        for (unsigned i=0;i<roots.size();++i) mark_reachable(assets.Visuals[roots[i]],assets.Visuals,visits);
        for (unsigned i=0;i<visits.size();++i) if (visits[i]!=1) good=false;
        if (!good) { failure="original_visual_reachability";break; }
        IReader* glow_reader=xr_r1_open_chunk_allow_empty(*level,fsL_GLOWS);
        good=glow_reader && glow_reader->length()%18==0;
        if (good) {
            glow_count=glow_reader->length()/18;glows.resize(glow_count);
            const u8* bytes=static_cast<const u8*>(glow_reader->pointer());
            for (unsigned i=0;i<glow_count;++i) if (!xr_r1_decode_glow_le(bytes+18*i,18,assets.Shaders.size(),&glows[i])) good=false;
        }
        if (glow_reader) glow_reader->close();
        if (!good) { failure="original_glow_chunk";break; }
        unsigned triangles=0;for (unsigned i=0;i<lod0_triangles.size();++i) triangles+=lod0_triangles[i];
        Msg("R1_ORIGINAL_SCENE_GEOMETRY_READY visuals=%u normal=%u hierarchy=%u progressive=%u links=%u windows=%u sectors=%u portals=%u glows=%u triangles=%u",
            assets.Visuals.size(),normal_count,hierarchy_count,progressive_count,links,windows,roots.size(),portal_count,glow_count,triangles);
        Msg("R1_ORIGINAL_LOAD_COMPLETE visibility_policy_selected_by_caller glow_draw=NOT_TESTED");
        loaded=valid=true;
    } while(false);
    if (geometry) FS.r_close(geometry);
    if (sectors) sectors->close();if (objects) objects->close();
    if (portals) portals->close();
    if (library) FS.r_close(library);if (level) FS.r_close(level);
    if (!valid) Msg("R1_ORIGINAL_SCENE_LOAD_FAILED stage=%s",failure?failure:"unknown");
    return valid;
}

bool xrR1OriginalScene::load_queries()
{
    if (!loaded || queries) { failure="original_query_state";return false; }
    queries=xr_new<xrR1OriginalQueries>();
    if (!queries->load(context.scene_assets())) { failure=queries->error();return false; }
    return true;
}
bool xrR1OriginalScene::load_glows()
{
    if (!loaded || !queries || glow_manager || spatial_space || g_SpatialSpace) { failure="original_glow_load_state";return false; }
    spatial_space=xr_new<ISpatial_DB>();g_SpatialSpace=spatial_space;
    Fbox bounds=queries->bounds();spatial_space->initialize(bounds);
    xr_r1_bind_static_spatial_queries(queries,&context.scene_assets(),environment.far_plane());
    glow_manager=xr_new<CGlowManager>();
    IReader* level=FS.r_open("$level$","level");
    IReader* records=level?level->open_chunk(fsL_GLOWS):NULL;
    if (!records) { if (level) FS.r_close(level);failure="original_glow_records";return false; }
    glow_manager->Load(records);records->close();FS.r_close(level);
    u32 hash=0;
    if (xr_r1_static_live_glows()!=glows.size() || glow_manager->NativeLoaded()!=glows.size() || !glow_manager->NativeVerifyLoaded(context.scene_assets().Sectors.size(),&hash) ||
        spatial_space->stat_objects!=glows.size() || !spatial_space->verify()) { failure="original_glow_loaded_state";return false; }
    Msg("R1_ORIGINAL_GLOWS_LOADED glows=%u spatial_objects=%u spatial_nodes=%u source_hash=%08x loader=CGlowManager_Load drawing=NOT_TESTED",
        glow_manager->NativeLoaded(),spatial_space->stat_objects,spatial_space->stat_nodes,hash);
    return true;
}

bool xrR1OriginalScene::enable_glow_drawing()
{
    if (!glow_manager || !spatial_space || !queries) { failure="original_glow_draw_state";return false; }
    glow_drawing=true;return true;
}
void xrR1OriginalScene::set_frame_delta(float delta)
{
    R_ASSERT(delta>0 && delta<=.1f);Device.fTimeDelta=delta;
}

bool xrR1OriginalScene::validate_glow_queries()
{
    if (!queries || glows.empty()) { failure="original_glow_query_state";return false; }
    CInifile cameras("game:\\source\\camera_probe.ltx");
    unsigned samples=0,blocked_count=0,repeats=0;u32 hash=2166136261u;
    for (unsigned pose=0;pose<3;++pose) {
        char section[32];sprintf_s(section,sizeof(section),"pose%u",pose);
        const Fvector eye=cameras.r_fvector3(section,"position");
        for (unsigned i=0;i<glows.size();++i) {
            Fvector target,dir;target.set(glows[i].position[0],glows[i].position[1],glows[i].position[2]);
            dir.sub(target,eye);float range=dir.magnitude();
            if (!(range>EPS_S)) { failure="original_glow_query_range";return false; }
            dir.div(range);collide::ray_cache cache;
            const bool blocked=queries->occluded(eye,dir,range,&cache);
            if (!cache.similar(eye,dir,range) || queries->occluded(eye,dir,range,&cache)!=blocked) {
                failure="original_glow_similar_cache";return false;
            }
            // Force the original cached-triangle branch without changing the
            // actual query or cached geometry; a miss re-queries the real model.
            cache.start.x+=1;
            if (queries->occluded(eye,dir,range,&cache)!=blocked) { failure="original_glow_triangle_cache";return false; }
            ++samples;repeats+=2;if (blocked) ++blocked_count;hash=(hash^u8(blocked?1:0))*16777619u;
            Msg("R1_ORIGINAL_GLOW_RAY pose=%u glow=%u blocked=%u",pose,i,blocked?1:0);
        }
    }
    Msg("R1_ORIGINAL_GLOW_QUERIES PASS glows=%u samples=%u cache_repeats=%u blocked=%u mask_hash=%08x path=original_static_RayTest",
        glows.size(),samples,repeats,blocked_count,hash);
    return true;
}

bool xrR1OriginalScene::render_detected_sector(const Fvector& position,const Fvector& direction,const Fvector& up,const Fmatrix& projection)
{
    if (!queries) { failure="original_queries_missing";return false; }
    CSector* detected=queries->detect(position,context.scene_assets(),Device.dwFrame%20==0);
    if (detected) last_sector=detected;
    if (!last_sector) { failure="original_sector_not_found";return false; }
    last_near_hits=queries->mark_near_portals(position,context.scene_assets());
    unsigned seed=0;
    while (seed<context.scene_assets().Sectors.size() && context.scene_assets().Sectors[seed]!=last_sector) ++seed;
    return render_portal_seed(position,direction,up,projection,seed);
}
unsigned xrR1OriginalScene::current_sector()
{
    const xr_vector<CSector*>& sectors=context.scene_assets().Sectors;
    unsigned id=0;while (id<sectors.size() && sectors[id]!=last_sector) ++id;
    return id;
}

bool xrR1OriginalScene::render_all_sectors(const Fvector& position,const Fvector& direction,const Fvector& up,const Fmatrix& projection)
{
    return render(position,direction,up,projection,0xFFFFFFFFu);
}
bool xrR1OriginalScene::render_portal_seed(const Fvector& position,const Fvector& direction,const Fvector& up,const Fmatrix& projection,unsigned seed)
{
    if (seed>=context.scene_assets().Sectors.size()) { failure="original_portal_seed";return false; }
    return render(position,direction,up,projection,seed);
}
bool xrR1OriginalScene::render(const Fvector& position,const Fvector& direction,const Fvector& up,const Fmatrix& projection,unsigned seed)
{
    if (!loaded) return false;
    Device.vCameraPosition=position;Device.vCameraDirection=direction;Device.vCameraTop=up;
    Device.vCameraRight.crossproduct(up,direction);Device.vCameraRight.normalize();
    Device.vCameraTop.crossproduct(direction,Device.vCameraRight);Device.vCameraTop.normalize();
    Device.mView.build_camera_dir(position,direction,up);Device.mProject=projection;
    Device.mFullTransform.mul(projection,Device.mView);
    CFrustum frustum;frustum.CreateFromMatrix(Device.mFullTransform,FRUSTUM_P_ALL);
    xr_vector<IRender_Visual*> draw;
    xrR1StaticAssets& assets=context.scene_assets();
    unsigned visited_sectors=assets.Sectors.size(),portal_frustums=0;
    if (seed==0xFFFFFFFFu) {
        for (unsigned i=0;i<assets.Sectors.size();++i) visible_leaves(assets.Sectors[i]->root(),frustum,draw);
    } else {
        frustum.CreateFromMatrix(Device.mFullTransform,FRUSTUM_P_LRTB|FRUSTUM_P_FAR);
        PortalTraverser.traverse(assets.Sectors[seed],frustum,Device.vCameraPosition,Device.mFullTransform,CPortalTraverser::VQ_SCISSOR);
        visited_sectors=PortalTraverser.r_sectors.size();
        for (unsigned i=0;i<visited_sectors;++i) {
            CSector* sector=static_cast<CSector*>(PortalTraverser.r_sectors[i]);
            portal_frustums+=sector->r_frustums.size();
            for (unsigned j=0;j<sector->r_frustums.size();++j) {
                xr_vector<IRender_Visual*> candidate;
                visible_leaves(sector->root(),sector->r_frustums[j],candidate);
                for (unsigned k=0;k<candidate.size();++k) if (std::find(draw.begin(),draw.end(),candidate[k])==draw.end()) draw.push_back(candidate[k]);
            }
        }
    }
    if (Device.dwFrame%20==0) Msg("R1_ORIGINAL_VISIBILITY frame=%u mode=%s seed=%u sectors=%u frustums=%u HOM=off SSA=off fade=off",
        Device.dwFrame,seed==0xFFFFFFFFu?"all_sectors_validation":"original_portal_clipping",seed,visited_sectors,portal_frustums);
    RCache.OnFrameBegin();
    RCache.set_xform_world(Fidentity);RCache.set_xform_view(Device.mView);RCache.set_xform_project(projection);
    RCache.set_CullMode(CULL_CCW);
    for (unsigned priority=0;priority<4;++priority) for (unsigned i=0;i<draw.size();++i)
        if (draw[i]->shader->E[0]->flags.iPriority==priority) { RCache.set_Shader(draw[i]->shader);draw[i]->Render(1.0f); }
    if (Device.dwFrame%20==0) Msg("R1_ORIGINAL_FRAME frame=%u visible_leaves=%u draw_calls=%u",Device.dwFrame,draw.size(),RCache.stat.calls);
    if (glow_drawing) {
        R_ASSERT(Device.fTimeDelta>0 && Device.fTimeDelta<=.1f);
        glow_manager->NativeBeginFrame();
        CFrustum spatial_view;spatial_view.CreateFromMatrix(Device.mFullTransform,FRUSTUM_P_LRTB|FRUSTUM_P_FAR);
        spatial_space->q_frustum(spatial_candidates,ISpatial_DB::O_ORDERED,STYPE_RENDERABLE,spatial_view);
        // Same front-to-back comparator/order as CRender::Calculate.
        std::sort(spatial_candidates.begin(),spatial_candidates.end(),spatial_front_to_back);
        unsigned no_sector=0,sector_culled=0,frustum_culled=0;
        for (unsigned i=0;i<spatial_candidates.size();++i) {
            ISpatial* spatial=spatial_candidates[i];spatial->spatial_updatesector();
            CSector* sector=static_cast<CSector*>(spatial->spatial.sector);
            if (!sector) { ++no_sector;continue; }
            if (seed!=0xFFFFFFFFu && sector->r_marker!=PortalTraverser.i_marker) { ++sector_culled;continue; }
            bool visible=false;
            if (seed==0xFFFFFFFFu) visible=spatial_view.testSphere_dirty(spatial->spatial.sphere.P,spatial->spatial.sphere.R)!=FALSE;
            else for (unsigned f=0;f<sector->r_frustums.size();++f)
                if (sector->r_frustums[f].testSphere_dirty(spatial->spatial.sphere.P,spatial->spatial.sphere.R)) { visible=true;break; }
            if (!visible) { ++frustum_culled;continue; }
            CGlow* glow=dynamic_cast<CGlow*>(spatial);R_ASSERT2(glow,"Non-glow object in static glow database");
            glow_manager->add(glow);
        }
        const unsigned before=RCache.stat.calls;glow_manager->Render();
        const xr_r1_glow_frame_stats& stats=glow_manager->NativeFrameStats();
        R_ASSERT(RCache.stat.calls-before==stats.batches);
        if (Device.dwFrame%20==19) Msg("R1_ORIGINAL_GLOW_FRAME frame=%u candidates=%u no_sector=%u sector_culled=%u frustum_culled=%u selected=%u tests=%u blocked=%u sprites=%u batches=%u",
            Device.dwFrame,spatial_candidates.size(),no_sector,sector_culled,frustum_culled,stats.selected,stats.tests,stats.blocked,stats.sprites,stats.batches);
    }
    RCache.OnFrameEnd();++Device.dwFrame;
    return true;
}

bool xrR1OriginalScene::shutdown()
{
    if (!context.resource_manager()) return true;
    HW.pDevice->BlockUntilIdle();RCache.OnFrameEnd();
    xrR1StaticAssets& assets=context.scene_assets();
    spatial_candidates.clear_and_free();glow_drawing=false;
    if (glow_manager) { glow_manager->Unload();R_ASSERT(glow_manager->NativeLoaded()==0);xr_delete(glow_manager); }
    R_ASSERT(xr_r1_static_live_glows()==0);
    if (spatial_space) {
        R_ASSERT(spatial_space->stat_objects==0 && spatial_space->verify());
        Msg("R1_ORIGINAL_SPATIAL_RELEASE objects=%u nodes=%u",spatial_space->stat_objects,spatial_space->stat_nodes);
        xr_delete(spatial_space);g_SpatialSpace=NULL;
    }
    xr_r1_bind_static_spatial_queries(NULL,NULL,0);
    xr_delete(queries);last_sector=NULL;
    PortalTraverser.r_sectors.clear_and_free();PortalTraverser.f_portals.clear_and_free();PortalTraverser.i_start=NULL;
    for (unsigned i=0;i<assets.Portals.size();++i) xr_delete(assets.Portals[i]);
    assets.Portals.clear_and_free();
    for (unsigned i=0;i<assets.Sectors.size();++i) xr_delete(assets.Sectors[i]);
    assets.Sectors.clear_and_free();glows.clear_and_free();
    for (unsigned i=assets.Visuals.size();i>0;--i) { assets.Visuals[i-1]->Release();xr_delete(assets.Visuals[i-1]); }
    assets.Visuals.clear_and_free();roots.clear_and_free();lod0_triangles.clear_and_free();
    environment.unbind(*context.resource_manager());loaded=false;
    return context.shutdown();
}
#endif
