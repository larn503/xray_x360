#include "../../xr_3da/stdafx.h"
#include "../../xr_3da/ResourceManager.h"
#include "../../xr_3da/xrLevel.h"
#include "../../xr_3da/xrRender_R1/original_material_library_xbox.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/original_material_pipeline_xbox.h"
#include "../../xr_3da/xrRender_R1/original_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/static_camera_input.h"

static void original_memory(const char* stage)
{
    MEMORYSTATUS status;ZeroMemory(&status,sizeof(status));status.dwLength=sizeof(status);GlobalMemoryStatus(&status);
    Msg("R1_ORIGINAL_MEMORY stage=%s total_phys=%u avail_phys=%u xr_alloc_calls=%u source=guest_api",
        stage,status.dwTotalPhys,status.dwAvailPhys,Memory.stat_calls);
}
static void original_le32(u8* bytes,u32 value) { for (unsigned i=0;i<4;++i) bytes[i]=u8(value>>(8*i)); }
static bool save_original_image(xrRuntimeGraphics& graphics,const char* name,DWORD* captured_center=NULL)
{
    const unsigned width=640,height=360;
    DWORD* pixels=xr_alloc<DWORD>(width*height);
    if (!pixels) return false;
    if (!graphics.capture(pixels,width*height)) { xr_free(pixels);return false; }
    char path[128];sprintf_s(path,sizeof(path),"game:\\captures\\%s.bmp",name);
    HANDLE file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    bool valid=file!=INVALID_HANDLE_VALUE;
    u8 header[54]={0};header[0]='B';header[1]='M';original_le32(header+2,54+width*height*4);original_le32(header+10,54);
    original_le32(header+14,40);original_le32(header+18,width);original_le32(header+22,0u-height);
    header[26]=1;header[28]=32;original_le32(header+34,width*height*4);
    DWORD written=0;
    if (valid) valid=WriteFile(file,header,sizeof(header),&written,NULL) && written==sizeof(header);
    u8 row[width*4];
    for (unsigned y=0;y<height && valid;++y) {
        for (unsigned x=0;x<width;++x) original_le32(row+4*x,pixels[y*width+x]);
        valid=WriteFile(file,row,sizeof(row),&written,NULL) && written==sizeof(row);
    }
    if (file!=INVALID_HANDLE_VALUE) { if (!FlushFileBuffers(file)) valid=false;if (!CloseHandle(file)) valid=false; }
    Msg("R1_ORIGINAL_CAPTURE name=%s saved=%u center=%08x",name,valid?1:0,pixels[(height/2)*width+width/2]);
    if (captured_center) *captured_center=pixels[(height/2)*width+width/2];
    xr_free(pixels);return valid;
}
static bool save_original_capture(xrRuntimeGraphics& graphics,unsigned pose)
{
    char name[32];sprintf_s(name,sizeof(name),"original_pose%u",pose);
    return save_original_image(graphics,name);
}
static bool probe_original_geometry()
{
    const bool portal_mode=FS.exist("$scene_data$","portal_probe.txt");
    const bool query_mode=FS.exist("$scene_data$","query_probe.txt");
    xrRuntimeGraphics graphics;
    xrR1OriginalScene scene;
    original_memory("before_geometry");
    bool valid=graphics.initialize(640,360,true) && scene.initialize(graphics.device_handle(),640,360) && scene.load();
    if (valid && query_mode) valid=scene.load_queries();
    if (valid && FS.exist("$scene_data$","glow_queries_probe.txt")) valid=scene.validate_glow_queries();
    if (valid && FS.exist("$scene_data$","glows_load_probe.txt")) valid=scene.load_glows();
    unsigned frames=0;
    if (valid) {
        original_memory("geometry_loaded");
        CInifile camera("game:\\source\\camera_probe.ltx");
        Fmatrix projection;projection.build_projection(PI/3,360.f/640.f,.2f,scene.far_plane());
        for (unsigned frame=0;frame<60;++frame) {
            const unsigned pose=frame/20;char section[32];sprintf_s(section,sizeof(section),"pose%u",pose);
            Fvector eye=camera.r_fvector3(section,"position"),direction=camera.r_fvector3(section,"direction"),up;up.set(0,1,0);
            direction.normalize();
            if (frame%20==0) Msg("R1_ORIGINAL_CAMERA pose=%u eye=%f,%f,%f direction=%f,%f,%f",pose,eye.x,eye.y,eye.z,direction.x,direction.y,direction.z);
            if (!graphics.clear(0xFF24231F)) { valid=false;break; }
            const bool rendered=query_mode?scene.render_detected_sector(eye,direction,up,projection):
                portal_mode?scene.render_portal_seed(eye,direction,up,projection,camera.r_u32(section,"sector")):
                scene.render_all_sectors(eye,direction,up,projection);
            if (!rendered) { valid=false;break; }
            if (frame%20==0 && !save_original_capture(graphics,pose)) { valid=false;break; }
            if (!graphics.present()) { valid=false;break; }
            ++frames;
        }
        original_memory("frames_complete");
    } else Msg("R1_ORIGINAL_GEOMETRY_FAILED reason=%s",scene.error()?scene.error():"graphics_initialize");
    valid=scene.shutdown() && valid;valid=graphics.shutdown() && valid;
    original_memory("geometry_released");
    Msg("R1_ORIGINAL_GEOMETRY_BRINGUP %s frames=%u portal_traversal=%s glow_draw=NOT_TESTED",valid?"PASS":"FAIL",frames,query_mode?"original_CDB_detected":portal_mode?"original_controlled_seed":"NOT_TESTED");
    return valid;
}

static bool probe_original_material_pipeline()
{
    xrRuntimeGraphics graphics;
    xrR1StaticScene context;
    xrR1StaticEnvironment environment;
    xr_vector<ref_shader> shaders;
    bool valid=graphics.initialize(640,360,true) && context.initialize(graphics.device_handle(),640,360,false);
    if (valid) {
        IReader* level=FS.r_open("$level$","level");
        IReader* library=FS.r_open("$scene_data$","shaders.xr");
        valid=level && library && xr_r1_create_original_scene_materials(*context.resource_manager(),*level,*library,environment,shaders);
        if (library) FS.r_close(library);
        if (level) FS.r_close(level);
    }
    shaders.clear_and_free();
    if (context.resource_manager()) environment.unbind(*context.resource_manager());
    valid=context.shutdown() && valid;
    valid=graphics.shutdown() && valid;
    Msg("R1_ORIGINAL_MATERIAL_PIPELINE %s",valid?"PASS":"FAIL");
    return valid;
}

static bool probe_original_shader_programs()
{
    xrRuntimeGraphics graphics;
    xrR1StaticScene context;
    bool valid=graphics.initialize(640,360,true) && context.initialize(graphics.device_handle(),640,360,false);
    if (valid) {
        CResourceManager& manager=*context.resource_manager();
        const char* names[]={"lmap","lmap_dt","vert","vert_dt"};
        for (unsigned i=0;i<4;++i) {
            ref_vs vertex=manager._CreateVS(names[i]);
            ref_ps plain=manager._CreatePS(names[i]);
            ref_ps fog=manager._CreatePS(names[i],true);
            valid=valid && vertex && vertex->vs && plain && plain->ps && fog && fog->ps &&
                plain!=fog && manager._CreatePS(names[i],true)==fog._get() &&
                fog->constants.get("fog_color") && !plain->constants.get("fog_color");
            Msg("R1_ORIGINAL_SHADER_PROGRAM index=%u valid=%u vertex_constants=%u plain_constants=%u fog_constants=%u",
                i,valid?1:0,vertex->constants.table.size(),plain->constants.table.size(),fog->constants.table.size());
        }
    }
    valid=context.shutdown() && valid;
    valid=graphics.shutdown() && valid;
    Msg("R1_ORIGINAL_SHADER_PROGRAMS %s pairs=4 fog_variants=4",valid?"PASS":"FAIL");
    return valid;
}

#include "original_viewer.inl"

int __cdecl main()
{
    Core._initialize("xray_original",NULL,TRUE,"game:\\runtime_fs.ltx");
    int code=0;
    xrOriginalMaterialStats stats;
    {
        CResourceManager manager;
        IReader* level=FS.r_open("$level$","level");
        IReader* library=FS.r_open("$scene_data$","shaders.xr");
        IReader* table=level?level->open_chunk(fsL_SHADERS):NULL;
        xr_vector<xr_r1_shader_name> names;
        unsigned count=0;
        if (!table || !library || !xr_r1_shader_table_begin(*table,&count) || count>1024) {
            stats.failure="scene_material_inputs";code=1;
        } else {
            names.resize(count);
            for (unsigned i=0;i<count;++i) if (!xr_r1_shader_table_name(*table,names[i])) code=2;
            if (!table->eof()) code=2;
            if (!code && !xr_r1_load_original_materials(manager,*library,names,stats)) code=3;
        }
        Msg("R1_ORIGINAL_MATERIALS %s code=%d reason=%s library=%u required=%u loaded=%u families=%u,%u,%u,%u hash=%08x",
            code?"FAIL":"PASS",code,stats.failure?stats.failure:"none",stats.library_entries,
            stats.required_entries,stats.loaded_entries,stats.families[0],stats.families[1],
            stats.families[2],stats.families[3],stats.semantic_hash);
        xr_r1_release_original_materials(manager);
        if (!manager.NativeCachesEmpty() || !manager._GetBlenders().empty()) code=4;
        if (table) table->close();
        if (library) FS.r_close(library);
        if (level) FS.r_close(level);
        Msg("R1_ORIGINAL_MATERIALS_RELEASED code=%d",code);
    }
    if (!code && FS.exist("$scene_data$","gpu_probe.txt") &&
        !probe_original_shader_programs()) code=6;
    if (!code && FS.exist("$scene_data$","pipeline_probe.txt") &&
        !probe_original_material_pipeline()) code=7;
    if (!code && FS.exist("$scene_data$","geometry_probe.txt") && !probe_original_geometry()) code=8;
    if (!code && FS.exist("$scene_data$","view_probe.txt") && !probe_original_viewer()) code=9;
    Core._destroy();
    const bool core_clear=!mem_initialized && !xr_FS && !xr_EFS && !LogFile;
    if (!core_clear) code=5;
    char result[256];
    sprintf_s(result,sizeof(result),"ORIGINAL_MATERIAL_LOAD %s code=%d core_clear=%u loaded=%u hash=%08x\r\n",
        code?"FAIL":"PASS",code,core_clear?1u:0u,stats.loaded_entries,stats.semantic_hash);
    OutputDebugStringA(result);
    HANDLE output=CreateFileA("game:\\original_result.txt",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if (output==INVALID_HANDLE_VALUE) return 20;
    DWORD written=0;
    const bool saved=WriteFile(output,result,DWORD(strlen(result)),&written,NULL) && written==strlen(result) && FlushFileBuffers(output);
    CloseHandle(output);
    return saved?code:21;
}
