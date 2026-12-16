#include "stdafx.h"
#include "original_material_pipeline_xbox.h"
#include "original_material_library_xbox.h"
#include "../xrLevel.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
bool xr_r1_create_original_scene_materials(CResourceManager& manager,IReader& level,IReader& library,
    xrR1StaticEnvironment& environment,xr_vector<ref_shader>& shaders)
{
    if (!shaders.empty()) return false;
    IReader* table=level.open_chunk(fsL_SHADERS);
    unsigned count=0;
    if (!table) return false;
    xr_vector<xr_r1_shader_name> names;
    bool valid=xr_r1_shader_table_begin(*table,&count) && count>0 && count<=1024;
    if (valid) {
        names.resize(count);
        for (unsigned i=0;i<count;++i) if (!xr_r1_shader_table_name(*table,names[i])) valid=false;
        valid=valid && table->eof() && names[0].reserved;
    }
    table->close();
    if (!valid) { Msg("R1_ORIGINAL_PIPELINE_FAILED stage=shader_names");return false; }
    xrOriginalMaterialStats stats;
    if (!xr_r1_load_original_materials(manager,library,names,stats)) {
        Msg("R1_ORIGINAL_PIPELINE_FAILED stage=%s",stats.failure?stats.failure:"material_library");return false;
    }
    string_path weather;
    FS.update_path(weather,"$scene_data$","weather_indoor.ltx");
    if (!environment.load(weather,"weather_indoor_01") || !environment.bind(manager) ||
        !manager.m_textures_description.LoadStaticMetadata()) {
        Msg("R1_ORIGINAL_PIPELINE_FAILED stage=environment_or_texture_metadata");return false;
    }
    shaders.resize(count);
    unsigned created=0;
    xr_vector<shared_str> bound_names;
    for (unsigned i=1;i<count;++i) {
        if (names[i].reserved) { Msg("R1_ORIGINAL_PIPELINE_FAILED stage=unexpected_reserved_shader");return false; }
        shaders[i]=manager.CreateStatic(names[i].shader,names[i].textures);
        for (unsigned element=0;element<2;++element) {
            ShaderElement* material=shaders[i]->E[element]._get();
            for (unsigned pass=0;pass<material->passes.size();++pass) {
                STextureList* textures=material->passes[pass]->T._get();
                if (!textures) { Msg("R1_ORIGINAL_PIPELINE_FAILED stage=empty_texture_bindings index=%u",i);return false; }
                for (unsigned slot=0;slot<textures->size();++slot) {
                    CTexture* texture=(*textures)[slot].second._get();
                    if (!texture || !texture->flags.bLoaded || !texture->pSurface) {
                        Msg("R1_ORIGINAL_PIPELINE_FAILED stage=unloaded_texture index=%u element=%u slot=%u",i,element,slot);return false;
                    }
                    bool found=false;
                    for (unsigned j=0;j<bound_names.size();++j) if (bound_names[j]==texture->cName) found=true;
                    if (!found) {
                        bound_names.push_back(texture->cName);
                        unsigned hash=2166136261u;
                        const char* name=*texture->cName;
                        for (unsigned j=0;name[j];++j) hash=(hash^u8(name[j]))*16777619u;
                        Msg("R1_ORIGINAL_BOUND_TEXTURE hash=%08x payload=%u first_material=%u",hash,texture->flags.MemoryUsage,i);
                    }
                }
            }
        }
        ++created;
    }
    u32 base_bytes,base_count,lightmap_bytes,lightmap_count;
    manager._GetMemoryUsage(base_bytes,base_count,lightmap_bytes,lightmap_count);
    Msg("R1_ORIGINAL_MATERIAL_PIPELINE_READY entries=%u materials=%u textures=%u texture_payload=%u lightmaps=%u far=%f",
        count,created,base_count+lightmap_count,base_bytes+lightmap_bytes,lightmap_count,environment.far_plane());
    return true;
}
#endif
