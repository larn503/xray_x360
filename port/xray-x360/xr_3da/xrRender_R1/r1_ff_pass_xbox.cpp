#include "../stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "../ResourceManager.h"
#include "../r_texture_stage_xbox.h"
#include "r1_ff_vertex.h"
#include "r1_ff_pass_xbox.h"

namespace {
struct program {
    xr_r1_ff_pixel pixel;
    xr_r1_ff_vertex vertex;
    IDirect3DVertexShader9* vs;
    IDirect3DPixelShader9* ps;
    unsigned uniform_register,uniform_count;
    bool vertex_only;
    program():vs(NULL),ps(NULL),uniform_register(0),uniform_count(0),vertex_only(false) {}
    ~program(){_RELEASE(vs);_RELEASE(ps);}
};
bool same_pixel(const xr_r1_ff_pixel& a,const xr_r1_ff_pixel& b)
{
    if(a.factor!=b.factor)return false;
    for(unsigned i=0;i<8;++i){
        const xr_r1_ff_stage& x=a.stages[i];const xr_r1_ff_stage& y=b.stages[i];
        if(x.color_op!=y.color_op||x.alpha_op!=y.alpha_op||x.texture!=y.texture||
            x.texcoord_index!=y.texcoord_index||x.transform_flags!=y.transform_flags)return false;
        for(unsigned j=0;j<3;++j)if(x.color_arg[j]!=y.color_arg[j]||x.alpha_arg[j]!=y.alpha_arg[j])return false;
    }return true;
}
bool same_vertex(const xr_r1_ff_vertex& a,const xr_r1_ff_vertex& b)
{
    return a.coordinates==b.coordinates&&a.position_components==b.position_components&&
        a.color_mask==b.color_mask&&a.texcoord_mask==b.texcoord_mask;
}
bool error(LPCSTR reason,unsigned stage=0,unsigned code=0,unsigned value=0)
{
    Msg("! R1_FF_PASS reason=%s stage=%u code=%u value=%u",reason,stage,code,value);return false;
}
bool compile(program& out)
{
    ID3DXBuffer *code=NULL,*messages=NULL;ID3DXConstantTable* constants=NULL;xr_r1_ff_vertex_error ve;
    HRESULT hr=xr_r1_ff_vertex_compile(&out.vertex,&out.pixel,&code,&messages,&constants,&ve);
    if(messages){Log("! R1 FF vertex compiler: ",(LPCSTR)messages->GetBufferPointer());_RELEASE(messages);}
    if(FAILED(hr)||!code){_RELEASE(code);_RELEASE(constants);return error("vertex_compile",ve.element,ve.code,unsigned(hr));}
    if(out.vertex.coordinates!=xr_r1_ff_vertex::clip_position){
        const bool object=out.vertex.coordinates==xr_r1_ff_vertex::object_position;
        D3DXCONSTANT_DESC d;UINT count=1;
        D3DXHANDLE handle=constants?constants->GetConstantByName(NULL,object?"m_WVP":"ff_viewport"):NULL;
        hr=handle?constants->GetConstantDesc(handle,&d,&count):E_FAIL;
        if(FAILED(hr)||count!=1||d.RegisterSet!=D3DXRS_FLOAT4||d.RegisterCount!=(object?4u:1u)||d.RegisterIndex>256-d.RegisterCount){
            _RELEASE(constants);_RELEASE(code);return error("vertex_uniform_metadata");
        }
        out.uniform_register=d.RegisterIndex;out.uniform_count=d.RegisterCount;
    }
    _RELEASE(constants);hr=HW.pDevice->CreateVertexShader((DWORD*)code->GetBufferPointer(),&out.vs);_RELEASE(code);
    if(FAILED(hr))return error("create_vertex",0,0,unsigned(hr));
    if(out.vertex_only)return true;
    xr_r1_ff_error pe;hr=xr_r1_ff_pixel_compile(&out.pixel,&code,&messages,&pe);
    if(messages){Log("! R1 FF pixel compiler: ",(LPCSTR)messages->GetBufferPointer());_RELEASE(messages);}
    if(FAILED(hr)||!code){_RELEASE(code);return error("pixel_compile",pe.stage,pe.code,unsigned(hr));}
    hr=HW.pDevice->CreatePixelShader((DWORD*)code->GetBufferPointer(),&out.ps);_RELEASE(code);
    return SUCCEEDED(hr)||error("create_pixel",0,0,unsigned(hr));
}
unsigned texture_kind(CTexture* texture)
{
    if(!texture)return xr_r1_ff_stage::null_binding;
    if(!texture->pSurface){
        if(texture->flags.bLoaded&&texture->cName.size()&&!stricmp(*texture->cName,"$null"))return xr_r1_ff_stage::null_binding;
        // A missing user surface or failed/nonready asset remains missing.
        return xr_r1_ff_stage::no_texture;
    }
    // Movies store packed YUVA and require the genuine yuv2rgb pass. Only
    // real RGB DDS sequence frames may enter the ordinary FF combiner.
    if(texture->pAVI||texture->pTheora)return xr_r1_ff_stage::no_texture;
    if(!texture->seqDATA.empty()){
        if(!texture->flags.bLoaded ||
            texture->pSurface->GetType()!=D3DRTYPE_TEXTURE)return xr_r1_ff_stage::no_texture;
    }
    switch(texture->pSurface->GetType()){
    case D3DRTYPE_TEXTURE:return xr_r1_ff_stage::texture_2d;
    case D3DRTYPE_CUBETEXTURE:return xr_r1_ff_stage::texture_cube;
    case D3DRTYPE_VOLUMETEXTURE:return xr_r1_ff_stage::texture_volume;
    default:return xr_r1_ff_stage::no_texture;
    }
}
}
struct xr_r1_ff_programs_xbox {
    xr_vector<program*> entries;
    ~xr_r1_ff_programs_xbox(){for(unsigned i=0;i<entries.size();++i)xr_delete(entries[i]);}
};

CResourceManager::CResourceManager():ff_programs_xbox(NULL),LSVM(NULL),bDeferredLoad(TRUE) {}

#include "../../xbox360/runtime/render/cell-shader-pair.h"
#include "../../xbox360/runtime/render/cell-shader-pair.inc"

bool CBackend::prepare_legacy_xbox()
{
    const bool generated = cell_shader_pair::stats.depth==1 && (!vs || !ps);
    const bool timed = generated && cell_shader_pair::measure_calls;
    const u64 start = timed ? cell_shader_pair::clock() : 0;
    const bool ok = Device.Resources && Device.Resources->ApplyLegacyPass_xbox(
        state,ff_geometry_xbox,textures_ps,xforms.m_wvp,vs,ps);
    if (generated) {
        ++cell_shader_pair::stats.generated;
        if (timed) cell_shader_pair::stats.generated_ticks += cell_shader_pair::clock()-start;
    }
    return ok;
}

bool xr_r1_apply_ff_states_xbox(const SimulatorStates& states,IDirect3DDevice9* device)
{
    if(!device)return false;
    // Validate the command domain before touching the real device.
    for(unsigned i=0;i<states.command_count_xbox();++i){xr_r1_state_command c;
        if(!states.command_xbox(i,&c)||c.type>xr_r1_state_command::texture_factor)return false;
        if(c.type==xr_r1_state_command::sampler_state&&!xr_r1_texture_stage_valid_xbox(c.v1))return false;
    }
    for(unsigned i=0;i<states.command_count_xbox();++i){xr_r1_state_command c;if(!states.command_xbox(i,&c))return false;
        if(c.type==xr_r1_state_command::render_state){
            u32 value=c.v2;if(c.v1==D3DRS_ZWRITEENABLE||c.v1==D3DRS_ALPHABLENDENABLE||c.v1==D3DRS_ALPHATESTENABLE)value=value?TRUE:FALSE;
            if(FAILED(device->SetRenderState((D3DRENDERSTATETYPE)c.v1,value)))return false;
        }else if(c.type==xr_r1_state_command::sampler_state){
            const u32 value=c.v2==D3DSAMP_MAGFILTER&&c.v3==D3DTEXF_ANISOTROPIC?D3DTEXF_LINEAR:c.v3;
            if(FAILED(device->SetSamplerState(c.v1,(D3DSAMPLERSTATETYPE)c.v2,value)))return false;
        }
    }return true;
}

SGeometry* CResourceManager::CreateGeom_xbox(const D3DVERTEXELEMENT9* decl,u32 count,u32 stride,
    u32 coordinates,IDirect3DVertexBuffer9* vb,IDirect3DIndexBuffer9* ib)
{
    xr_r1_ff_vertex inspected;xr_r1_ff_vertex_error e;
    if(!vb||!xr_r1_ff_vertex_inspect(decl,count,stride,coordinates,&inspected,&e)){
        error("geometry_metadata",0,!vb?0:e.code,coordinates);return NULL;
    }
    SDeclaration* declaration=_CreateDecl(const_cast<D3DVERTEXELEMENT9*>(decl));if(!declaration)return NULL;
    for(unsigned i=0;i<v_geoms.size();++i){SGeometry& g=*v_geoms[i];
        if(g.dcl==declaration&&g.vb==vb&&g.ib==ib&&g.vb_stride==stride&&g.vertex_space_xbox==coordinates)return &g;
    }
    SGeometry* g=xr_new<SGeometry>();g->dwFlags|=xr_resource_flagged::RF_REGISTERED;
    g->dcl=declaration;g->vb=vb;g->ib=ib;g->vb_stride=stride;g->vertex_space_xbox=coordinates;v_geoms.push_back(g);return g;
}
bool resptrcode_geom::create_xbox(const D3DVERTEXELEMENT9* decl,u32 count,u32 stride,
    u32 coordinates,IDirect3DVertexBuffer9* vb,IDirect3DIndexBuffer9* ib)
{
    SGeometry* geometry=Device.Resources?Device.Resources->CreateGeom_xbox(decl,count,stride,coordinates,vb,ib):NULL;
    if(!geometry)return false;_set(geometry);return true;
}

bool CResourceManager::ApplyLegacyPass_xbox(SState* state,SGeometry* geometry,CTexture* const* textures,
    const Fmatrix& wvp,IDirect3DVertexShader9* requested_vs,IDirect3DPixelShader9* requested_ps)
{
    if(!HW.pDevice||!state)return error("missing_device_state");
    if(requested_vs&&requested_ps){
        // The previous physical programs may have been generated for an FF
        // request; the backend's requested pointers alone cannot prove binding.
        return cell_shader_pair::bind_native(requested_vs,requested_ps);
    }
    if (cell_shader_pair::stats.depth) cell_shader_pair::invalidate();
    bool avg4=false, hud_crosshair=false;
    if(!requested_vs&&requested_ps){
        map_PS::const_iterator color=m_ps.find("simple_color");
        hud_crosshair=color!=m_ps.end()&&color->second&&color->second->ps==requested_ps;
        map_PS::const_iterator named=m_ps.find("avg4");
        avg4=named!=m_ps.end()&&named->second&&named->second->ps==requested_ps;
        if(avg4){
            if(!textures)return error("avg4_missing_textures");
            for(unsigned i=0;i<4;++i){
                char name[16];sprintf_s(name,"s_base%u",i);
                ref_constant c=named->second->constants.get(name);
                if(!c||c->type!=RC_sampler||c->destination!=RC_dest_sampler||c->samp.index!=i)
                    return error("avg4_sampler_metadata",i);
                if(texture_kind(textures[c->samp.index])!=xr_r1_ff_stage::texture_2d)
                    return error("avg4_missing_2d_surface",i,0,c->samp.index);
            }
        }
    }
    const bool native_pixel=avg4||hud_crosshair;
    if((requested_vs||requested_ps)&&!native_pixel){
        unsigned vs_matches=0,ps_matches=0;
        for(map_VS::const_iterator i=m_vs.begin();i!=m_vs.end();++i)if(requested_vs&&i->second&&i->second->vs==requested_vs){++vs_matches;Msg("R1_FF_MIXED_VS name=%s",i->first);}
        for(map_PS::const_iterator i=m_ps.begin();i!=m_ps.end();++i)if(requested_ps&&i->second&&i->second->ps==requested_ps){++ps_matches;Msg("R1_FF_MIXED_PS name=%s",i->first);}
        Msg("R1_FF_MIXED_INTERFACE vs=%u ps=%u vs_names=%u ps_names=%u geometry=%u space=%u stride=%u declaration=%u commands=%u",requested_vs?1:0,requested_ps?1:0,vs_matches,ps_matches,geometry?1:0,geometry?geometry->vertex_space_xbox:u32(-1),geometry?geometry->vb_stride:0,geometry&&geometry->dcl?u32(geometry->dcl->dcl_code.size()):0,state->state_code.command_count_xbox());
        if(textures)for(unsigned i=0;i<8;++i)if(textures[i])Msg("R1_FF_MIXED_TEXTURE slot=%u name=%s loaded=%u surface=%u",i,*textures[i]->cName,u32(textures[i]->flags.bLoaded),textures[i]->pSurface?1:0);
        for(unsigned i=0;i<state->state_code.command_count_xbox();++i){xr_r1_state_command c;if(state->state_code.command_xbox(i,&c))Msg("R1_FF_MIXED_COMMAND index=%u type=%u a=%u b=%u c=%u",i,c.type,c.v1,c.v2,c.v3);}
        return error("mixed_program_interface_not_verified");
    }
    if(!geometry||!geometry->dcl||!textures)return error("missing_geometry_textures");
    unsigned kinds[8];for(unsigned i=0;i<8;++i){
        CTexture* texture=textures[i];
        extern bool xr_pfx_demand_enabled();
        if(texture && !texture->flags.bLoaded && xr_pfx_demand_enabled() && texture->cName.size()) {
            LPCSTR n=*texture->cName;
            if((!_strnicmp(n,"pfx\\",4) || !_strnicmp(n,"pfx/",4)) && strstr(Core.Params,"-session_alife_new")) {
                texture->Load();
                if(!texture->flags.bLoaded || !texture->pSurface) return error("pfx_first_surface",i);
            }
        }
        if(texture&&!texture->pAVI && !texture->pTheora &&
            texture->flags.bLoaded && !texture->seqDATA.empty())
            texture->bind(i);
        kinds[i]=texture_kind(texture);
    }
    xr_r1_ff_pixel pixel;xr_r1_ff_error pe;
    if(avg4){
        // Vertex export routing only. The original requested PS performs the
        // actual four-sample average; no FF pixel program is compiled here.
        xr_r1_ff_pixel_defaults(pixel);
        for(unsigned i=0;i<4;++i){
            xr_r1_ff_stage& stage=pixel.stages[i];
            stage.color_op=stage.alpha_op=D3DTOP_SELECTARG1;
            stage.color_arg[1]=stage.alpha_arg[1]=D3DTA_TEXTURE;
            stage.texture=xr_r1_ff_stage::texture_2d;
        }
    }else if(hud_crosshair){
        // hud_crosshair.s uses original simple_color.ps, whose sole input is
        // COLOR0. Generate only the screen-space VS; retain the requested PS.
        for(unsigned i=0;i<8;++i)
            if(textures[i])return error("hud_crosshair_unexpected_texture",i);
        xr_r1_ff_pixel_defaults(pixel);
        xr_r1_ff_stage& color_stage=pixel.stages[0];
        color_stage.color_op=color_stage.alpha_op=D3DTOP_SELECTARG1;
        color_stage.color_arg[1]=color_stage.alpha_arg[1]=D3DTA_DIFFUSE;
        color_stage.texture=xr_r1_ff_stage::null_binding;
    }else if(!xr_r1_ff_pixel_capture(state->state_code,kinds,&pixel,&pe)){
        if(pe.stage<8){CTexture* texture=textures[pe.stage];
            Msg("R1_FF_TEXTURE_FAILURE stage=%u name=%s loaded=%u surface=%u type=%u avi=%u theora=%u sequence=%u kind=%u",
                pe.stage,texture?texture->cName.c_str():"<NULL>",texture?u32(texture->flags.bLoaded):0,
                texture&&texture->pSurface?1:0,texture&&texture->pSurface?u32(texture->pSurface->GetType()):0,
                texture&&texture->pAVI?1:0,texture&&texture->pTheora?1:0,texture?u32(texture->seqDATA.size()):0,kinds[pe.stage]);
        }
        return error("pixel_recipe",pe.stage,pe.code,pe.value);
    }
    xr_r1_ff_vertex vertex;xr_r1_ff_vertex_error ve;
    const xr_vector<D3DVERTEXELEMENT9>& elements=geometry->dcl->dcl_code;
    if(!xr_r1_ff_vertex_inspect(elements.empty()?NULL:&elements[0],unsigned(elements.size()),geometry->vb_stride,geometry->vertex_space_xbox,&vertex,&ve))return error("vertex_recipe",ve.element,ve.code,ve.value);
    if(avg4&&(vertex.coordinates!=xr_r1_ff_vertex::screen_rhw||vertex.position_components!=4||
        (vertex.texcoord_mask&15)!=15))return error("avg4_vertex_interface");
    if(hud_crosshair && (vertex.coordinates!=xr_r1_ff_vertex::screen_rhw ||
        vertex.position_components!=4 || vertex.color_mask!=1 || vertex.texcoord_mask ||
        geometry->vb_stride!=20))return error("hud_crosshair_vertex_interface");
    // The same user texture object may receive a new surface without changing
    // the backend texture-list pointer. Bind the actual current resources.
    for(unsigned i=0;i<8;++i)
        if(FAILED(HW.pDevice->SetTexture(i,textures[i]?textures[i]->pSurface:NULL)))return error("bind_texture",i);
    if(!ff_programs_xbox)ff_programs_xbox=xr_new<xr_r1_ff_programs_xbox>();
    program* entry=NULL;
    for(unsigned i=0;i<ff_programs_xbox->entries.size();++i){program* p=ff_programs_xbox->entries[i];if(p->vertex_only==native_pixel&&same_pixel(p->pixel,pixel)&&same_vertex(p->vertex,vertex)){entry=p;break;}}
    if(!entry){
        if(ff_programs_xbox->entries.size()>=1024)return error("program_cache_limit",0,0,1024);
        program* candidate=xr_new<program>();candidate->pixel=pixel;candidate->vertex=vertex;candidate->vertex_only=native_pixel;
        if(!compile(*candidate)){xr_delete(candidate);return false;}
        ff_programs_xbox->entries.push_back(candidate);entry=candidate;
        Msg("R1_FF_PROGRAM created=%u space=%u colors=%u uv=%u",ff_programs_xbox->entries.size(),vertex.coordinates,vertex.color_mask,vertex.texcoord_mask);
    }
    if(FAILED(HW.pDevice->SetVertexShader(entry->vs))||FAILED(HW.pDevice->SetPixelShader(native_pixel?requested_ps:entry->ps)))return error("bind_program");
    __declspec(align(16)) float values[16];
    if(vertex.coordinates==xr_r1_ff_vertex::object_position){
        const float* matrix=(const float*)&wvp;for(unsigned i=0;i<4;++i)for(unsigned j=0;j<4;++j)values[i*4+j]=matrix[j*4+i];
    }else if(vertex.coordinates==xr_r1_ff_vertex::screen_rhw){
        D3DVIEWPORT9 viewport;if(FAILED(HW.pDevice->GetViewport(&viewport))||!viewport.Width||!viewport.Height)return error("viewport");
        values[0]=float(viewport.Width);values[1]=float(viewport.Height);values[2]=float(viewport.X);values[3]=float(viewport.Y);
    }
    const bool applied=!entry->uniform_count||SUCCEEDED(HW.pDevice->SetVertexShaderConstantF(entry->uniform_register,values,entry->uniform_count));
    if(applied && hud_crosshair){
        static bool reported=false;
        if(!reported){
            reported=true;
            Msg("R1_HUD_CROSSHAIR native_ps=1 screen_rhw=1 color0=1 stride=20");
        }
    }
    return applied;
}

void CResourceManager::ClearLegacyPrograms_xbox()
{
    if(!ff_programs_xbox)return;
    if(HW.pDevice){CHK_DX(HW.pDevice->SetVertexShader(NULL));CHK_DX(HW.pDevice->SetPixelShader(NULL));}
    Msg("R1_FF_PROGRAM release_count=%u",ff_programs_xbox->entries.size());xr_delete(ff_programs_xbox);
}
#endif
