#include "../stdafx.h"
#include "../ResourceManager.h"
#include "../fmesh.h"
#include "../Frustum.h"
#include "static_scene_xbox.h"
#include "static_material_xbox.h"
#include "../blenders/Blender.h"
#include "../xrRender/FVisual.h"
#include "../xrRender/ogf_header_le.h"
#include "../xrRender/ogf_geometry_xbox.h"
#include "../xrRender/sector_root_le.h"
#include "../xrLevel.h"
#include "../../xrCore/stream_reader.h"
#include "../../xrCore/xr_chunk_header.h"
#include "level_geom_xbox_decl.h"
#include "level_geom_xbox_payload.h"
#include "level_geom_xbox_upload.h"
#include "level_shader_table_xbox.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
// These are the actual engine globals used by ResourceManager and RCache.
// Native graphics owns the borrowed device; this module owns their lifecycle.
CHW HW;
CRenderDevice Device;

namespace {
    // A bounded static target accepts at most 1024 metadata chunks per table.
    // This is a target limit, not an assertion that larger game levels work.
    bool chunk_table(IReader& reader, bool consecutive, unsigned& count) {
        const unsigned position = reader.tell();
        reader.rewind();
        const u8* bytes = static_cast<const u8*>(reader.pointer());
        const unsigned size = reader.length();
        unsigned at = 0; count = 0;
        bool valid = true;
        while (at < size) {
            xr_chunk_header header;
            if (count == 1024 || !xr_decode_chunk_header(bytes + at, size - at, &header) ||
                (consecutive && (header.raw_id & ~CFS_CompressMark) != count)) {
                valid = false; break;
            }
            at += 8 + header.size;
            ++count;
        }
        reader.seek(position);
        return valid;
    }
}

xrR1StaticScene::xrR1StaticScene() : resources(NULL), backend_ready(false),
    root_visual(0xFFFFFFFFu), failure(NULL) {}
xrR1StaticScene::~xrR1StaticScene() { shutdown(); }

bool xrR1StaticScene::initialize(IDirect3DDevice9* device, unsigned width, unsigned height,bool diagnostic_material)
{
    if (!device || !width || !height || resources || HW.pDevice || Device.Resources)
        return false;
    HW.pDevice = device;
    HW.Caps.geometry.bSoftware = FALSE;
    HW.Caps.geometry.dwRegisters = 256;
    HW.Caps.geometry_major = 3;
    HW.Caps.raster.dwStages = 1;
    Device.dwWidth = width; Device.dwHeight = height;
    Device.mView.identity();Device.mProject.identity();Device.mFullTransform.identity();
    Device.vCameraPosition.set(0,0,0);Device.vCameraDirection.set(0,0,1);
    Device.vCameraTop.set(0,1,0);Device.vCameraRight.set(1,0,0);
    // Original R1 _SetupStates defaults needed by alpha-tested materials.
    CHK_DX(HW.pDevice->SetRenderState(D3DRS_ALPHAFUNC,D3DCMP_GREATER));
    const float mip_bias=-0.5f;u32 mip_bits;CopyMemory(&mip_bits,&mip_bias,4);
    for (unsigned stage=0;stage<16;++stage) {
        CHK_DX(HW.pDevice->SetSamplerState(stage,D3DSAMP_MAXANISOTROPY,4));
        CHK_DX(HW.pDevice->SetSamplerState(stage,D3DSAMP_MIPMAPLODBIAS,mip_bits));
    }
    Device.Resources = resources = xr_new<CResourceManager>();
    Device.b_is_Ready = TRUE;
    xr_r1_bind_static_assets(&assets);
    RCache.OnDeviceCreate();
    backend_ready = true;
    if (diagnostic_material) resources->ED_UpdateBlender("native_static", xr_r1_create_static_material());
    resources->DeferredLoad(FALSE);
    Msg("R1_NATIVE_RESOURCES_READY streams=real manager=real");
    return true;
}

bool xrR1StaticScene::load()
{
    if (!resources || !visuals.empty() || !assets.VB.empty()) { failure="load_state"; return false; }
    failure = NULL;
    IReader* level = FS.r_open("$level$", "level");
    if (!level) { failure="level_open"; return false; }
    IReader *shaders=NULL, *objects=NULL, *sectors=NULL;
    CStreamReader* geometry=NULL;
    xr_vector<xr_r1_shader_name> names;
    xr_vector<xr_ogf_geometry_fields> references;
    bool loaded = false;
    do {
        unsigned chunks = 0;
        if (!chunk_table(*level,false,chunks)) { failure="level_chunks"; break; }
        u8 header[4];
        if (!level->r_chunk_safe(fsL_HEADER,header,sizeof(header)) ||
            xr_read_le16(header)!=XRCL_PRODUCTION_VERSION || xr_read_le16(header+2)>2) {
            failure="level_header"; break;
        }
        IReader* portals=xr_r1_open_chunk_allow_empty(*level,fsL_PORTALS);
        const bool portal_free=portals && portals->length()==0;
        if (portals) portals->close();
        if (!portal_free) { failure="static_target_requires_no_portals"; break; }
        shaders=level->open_chunk(fsL_SHADERS);
        unsigned shader_count=0;
        if (!shaders || !xr_r1_shader_table_begin(*shaders,&shader_count) || shader_count>1024) {
            failure="shader_table"; break;
        }
        names.resize(shader_count);
        bool valid=true;
        for (unsigned i=0;i<shader_count;++i) {
            if (!xr_r1_shader_table_name(*shaders,names[i]) ||
                (!names[i].reserved && !resources->_FindBlender(names[i].shader))) { valid=false; break; }
        }
        if (!valid || !shader_count || !names[0].reserved || !shaders->eof()) { failure="shader_names"; break; }
        Msg("R1_SCENE_LOAD stage=shader_metadata count=%u",shader_count);
        objects=level->open_chunk(fsL_VISUALS);
        unsigned object_count=0;
        if (!objects || !chunk_table(*objects,true,object_count) || !object_count) { failure="visual_chunks"; break; }
        references.resize(object_count);
        for (unsigned i=0;i<object_count;++i) {
            IReader* object=objects->open_chunk(i);
            xr_ogf_header_fields fields;
            unsigned object_chunks=0;
            valid=object && chunk_table(*object,false,object_chunks) &&
                xr_ogf_read_header_le(*object,&fields) && fields.type==MT_NORMAL &&
                fields.shader>0 && fields.shader<names.size() && !names[fields.shader].reserved &&
                xr_ogf_read_geometry_le(*object,&references[i]);
            if (object) object->close();
            if (!valid) break;
        }
        if (!valid) { failure="static_visual_metadata"; break; }
        Msg("R1_SCENE_LOAD stage=visual_metadata count=%u",object_count);
        sectors=level->open_chunk(fsL_SECTORS);
        unsigned sector_count=0;
        if (!sectors || !chunk_table(*sectors,true,sector_count) || sector_count!=1) { failure="single_sector_required"; break; }
        IReader* sector=sectors->open_chunk(0);
        unsigned sector_chunks=0;
        valid=sector && chunk_table(*sector,false,sector_chunks) &&
            xr_r1_sector_root_le(*sector,0,object_count,true,&root_visual);
        if (sector) sector->close();
        if (!valid) { failure="sector_root"; break; }
        // This first bounded target has one normal visual containing many
        // room surfaces. Hierarchy/portal traversal is not silently emulated.
        if (object_count!=1 || root_visual!=0) { failure="static_root_requires_one_normal_visual"; break; }
        Msg("R1_SCENE_LOAD stage=geometry_open");
        geometry=FS.rs_open("$level$","level.geom");
        Msg("R1_SCENE_LOAD stage=geometry_upload opened=%u",geometry?1:0);
        if (!xr_level_geom_xbox_upload(geometry,HW.pDevice,D3DUSAGE_WRITEONLY,
            fsL_VB,fsL_IB,assets.DCL,assets.VB,assets.IB)) { failure="geometry_upload"; break; }
        for (unsigned i=0;i<object_count;++i)
            if (!xr_ogf_geometry_buffers_valid(references[i],assets.DCL,assets.VB,assets.IB)) { valid=false; break; }
        if (!valid) { failure="geometry_references"; break; }
        Msg("R1_SCENE_LOAD stage=material_create");
        assets.Shaders.resize(names.size());
        for (unsigned i=1;i<names.size();++i)
            if (!names[i].reserved) assets.Shaders[i]=resources->Create(names[i].shader,names[i].textures);
        for (unsigned i=0;i<object_count;++i) {
            IReader* object=objects->open_chunk(i);
            Fvisual* visual=xr_new<Fvisual>();
            visual->Load("native_room",object,0);
            visuals.push_back(visual);
            object->close();
        }
        Msg("R1_SCENE_READY visuals=%u vb=%u ib=%u vertices=%u indices=%u sector_root=%u",
            visuals.size(),assets.VB.size(),assets.IB.size(),references[0].vertex_count,
            references[0].index_count,root_visual);
        loaded=true;
    } while(false);
    if (geometry) FS.r_close(geometry);
    if (sectors) sectors->close();
    if (objects) objects->close();
    if (shaders) shaders->close();
    FS.r_close(level);
    if (!loaded) { Msg("R1_SCENE_LOAD_FAILED stage=%s",failure?failure:"unknown"); unload(); }
    return loaded;
}

void xrR1StaticScene::unload()
{
    if (!resources) return;
    HW.pDevice->BlockUntilIdle();
    RCache.OnFrameEnd();
    for (unsigned i=0;i<visuals.size();++i) {
        visuals[i]->Release();
        xr_delete(visuals[i]);
    }
    visuals.clear_and_free();
    assets.Shaders.clear_and_free();
    xr_level_geom_xbox_release_buffers(assets.DCL,assets.VB,assets.IB);
    root_visual=0xFFFFFFFFu;
}

bool xrR1StaticScene::render(const Fmatrix& view, const Fmatrix& projection, bool depth)
{
    if (root_visual>=visuals.size()) { failure="render_state"; return false; }
    Device.mView=view; Device.mProject=projection;
    Device.mFullTransform.mul(projection,view);
    RCache.OnFrameBegin();
    RCache.set_Shader(visuals[root_visual]->shader);
    RCache.set_xform_world(Fidentity);
    RCache.set_xform_view(view);
    RCache.set_xform_project(projection);
    RCache.set_CullMode(CULL_NONE);
    CHK_DX(HW.pDevice->SetRenderState(D3DRS_ZENABLE,depth?TRUE:FALSE));
    CHK_DX(HW.pDevice->SetRenderState(D3DRS_ZWRITEENABLE,depth?TRUE:FALSE));
    CFrustum frustum;
    frustum.CreateFromMatrix(Device.mFullTransform,FRUSTUM_P_ALL);
    IRender_Visual* root=visuals[root_visual];
    const bool visible=frustum.testSphere_dirty(root->vis.sphere.P,root->vis.sphere.R)!=FALSE;
    if (visible) root->Render(1.0f);
    // Looking away is a valid frame, not a missing-renderer failure.
    const bool drew=RCache.stat.calls==(visible?1u:0u);
    RCache.OnFrameEnd();
    ++Device.dwFrame;
    return drew;
}

bool xrR1StaticScene::shutdown()
{
    if (!resources) return true;
    unload();
    if (backend_ready) {
        RCache.OnFrameEnd();
        RCache.OnDeviceDestroy();
        backend_ready = false;
    }
    xr_r1_bind_static_assets(NULL);
    CResourceManager::map_Blender& blenders=resources->_GetBlenders();
    for (CResourceManager::map_BlenderIt it=blenders.begin();it!=blenders.end();++it) {
        xr_free((char*&)it->first);
        xr_delete(it->second);
    }
    blenders.clear();
    resources->m_textures_description.UnLoad();
    const bool caches_empty = resources->NativeCachesEmpty();
    R_ASSERT2(caches_empty, "Native R1 resource references survived teardown");
    Device.b_is_Ready = FALSE;
    xr_delete(resources); // original destructor unregisters/dumps actual caches
    Device.Resources = NULL;
    HW.pDevice = NULL;
    Msg("R1_NATIVE_RESOURCES_STOPPED");
    return caches_empty;
}
#endif
