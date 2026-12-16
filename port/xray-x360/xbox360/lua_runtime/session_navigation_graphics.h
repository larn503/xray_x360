#pragma once
#include "../../xr_3da/ResourceManager.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
#include "../../xr_3da/xrRender_R1/original_material_library_xbox.h"
#include "../../xr_3da/FVF.h"
#ifdef DEBUG
#include "../../xr_3da/xrGame/profiler.h"
struct navigation_profiler_audit : public CProfiler {
    bool collected()const{return m_portions.size()==1&&!strcmp(m_portions[0].m_timer_id,"navigation_loader");}
    bool empty()const{return m_portions.empty();}
};
#endif

static bool navigation_material(xrR1StaticScene& owner){
    IReader* source=FS.r_open("game:\\shaders.xr");if(!source)return false;
    xr_vector<xr_r1_shader_name> names(1);ZeroMemory(&names[0],sizeof(names[0]));
    strcpy_s(names[0].shader,sizeof(names[0].shader),"debug\\ai_nodes");strcpy_s(names[0].textures,sizeof(names[0].textures),"$null");names[0].reserved=false;
    xrOriginalMaterialStats stats;const bool valid=xr_r1_load_original_materials(*owner.resource_manager(),*source,names,stats)&&stats.required_entries==1&&stats.loaded_entries==1&&stats.families[3]==1;
    FS.r_close(source);return valid;
}
static void navigation_quad(ref_geom& geometry,float left,float right,float bottom,float top,float depth,u32 color){
    u32 offset=0;FVF::L* vertices=(FVF::L*)RCache.Vertex.Lock(4,geometry->vb_stride,offset);
    vertices[0].set(left,bottom,depth,color);vertices[1].set(left,top,depth,color);
    vertices[2].set(right,bottom,depth,color);vertices[3].set(right,top,depth,color);
    RCache.Vertex.Unlock(4,geometry->vb_stride);RCache.set_Geometry(geometry);RCache.Render(D3DPT_TRIANGLELIST,offset,0,4,0,2);
}
static void navigation_le32(u8* bytes,u32 value){for(u32 i=0;i<4;++i)bytes[i]=u8(value>>(8*i));}
static bool navigation_image(xrRuntimeGraphics& graphics,u32 cycle,u32 pose,DWORD* pixels){
    if(!graphics.capture(pixels,640*360))return false;
    char path[96];sprintf_s(path,sizeof(path),"game:\\captures\\navigation_%u_%u.bmp",cycle,pose);
    HANDLE file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);if(file==INVALID_HANDLE_VALUE)return false;
    u8 header[54]={0};header[0]='B';header[1]='M';navigation_le32(header+2,54+640*360*4);navigation_le32(header+10,54);navigation_le32(header+14,40);navigation_le32(header+18,640);navigation_le32(header+22,0u-360);header[26]=1;header[28]=32;navigation_le32(header+34,640*360*4);
    DWORD written=0;bool good=WriteFile(file,header,sizeof(header),&written,NULL)&&written==sizeof(header);u8 row[640*4];
    for(u32 y=0;y<360&&good;++y){for(u32 x=0;x<640;++x)navigation_le32(row+4*x,pixels[y*640+x]);good=WriteFile(file,row,sizeof(row),&written,NULL)&&written==sizeof(row);}
    if(!FlushFileBuffers(file))good=false;if(!CloseHandle(file))good=false;return good;
}
static bool navigation_passes(ref_shader& shader){
    for(u32 element=0;element<6;++element){
        ShaderElement* e=shader->E[element]._get();if(!e||e->passes.size()!=1)return false;
        SPass* pass=e->passes[0]._get();if(!pass||!pass->vs||!pass->ps||!pass->vs->vs||!pass->ps->ps||!pass->T||!pass->T->empty())return false;
    }
    return true;
}
static bool navigation_frame(xrRuntimeGraphics& graphics,ref_shader& shader,ref_geom& geometry,u32 cycle,u32 pose){
    if(!graphics.clear(0xff102030))return false;
    RCache.OnFrameBegin();Fmatrix world;world.identity();world._41=pose==2?.5f:pose==3?4.f:0;
    RCache.set_xform_world(world);RCache.set_xform_view(Fidentity);RCache.set_xform_project(Fidentity);RCache.set_CullMode(CULL_NONE);RCache.set_Shader(shader);
    if(pose==1)navigation_quad(geometry,-.25f,.75f,-.75f,.75f,.7f,0xff20d040);
    navigation_quad(geometry,-.75f,.25f,-.5f,.5f,.2f,0x00e02040);
    if(pose!=1)navigation_quad(geometry,-.25f,.75f,-.75f,.75f,.7f,0xff20d040);
    DWORD* pixels=xr_alloc<DWORD>(640*360);const bool saved=navigation_image(graphics,cycle,pose,pixels);
    bool good=saved&&(pixels[16*640+16]&0xffffff)==0x102030;
    if(pose<2)good=good&&(pixels[180*640+160]&0xffffff)==0xe02040&&(pixels[180*640+320]&0xffffff)==0xe02040&&(pixels[180*640+480]&0xffffff)==0x20d040;
    if(pose==2)good=good&&(pixels[180*640+160]&0xffffff)==0x102030&&(pixels[180*640+320]&0xffffff)==0xe02040&&(pixels[180*640+480]&0xffffff)==0xe02040;
    if(pose==3)for(u32 i=0;i<640*360;++i)good=good&&(pixels[i]&0xffffff)==0x102030;
    xr_free(pixels);RCache.OnFrameEnd();++Device.dwFrame;return graphics.present()&&good;
}
