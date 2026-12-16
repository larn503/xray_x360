// Owned callback cases compared with independent direct calls to the genuine
// CBlender methods. This checks Lua scheduling, not a replacement renderer.
static u32 lua_pass_matrix_cases=0;
static bool lua_pass_matrix_valid=true;
static ref_selement lua_pass_reference(u32 id,bool fog)
{
    ShaderElement output;CBlender_Compile C;C.SH=&output;C.BT=NULL;
    C.bEditor=FALSE;C.bDetail=FALSE;C.detail_texture=NULL;C.detail_scaler=NULL;
    C.r_Pass("base_lplanes","base_lplanes",fog);
    if(id==8){C.PassSET_ZB(FALSE,FALSE);C.PassSET_ablend_mode(TRUE,D3DBLEND_SRCALPHA,D3DBLEND_INVSRCALPHA);C.PassSET_ablend_aref(TRUE,127);}
    const u32 stage=C.r_Sampler("s_base",0);R_ASSERT(stage!=u32(-1));
    C.i_Texture(stage,"$user$ff_pass");C.i_Address(stage,D3DTADDRESS_CLAMP);C.i_Filter(stage,D3DTEXF_LINEAR,D3DTEXF_NONE,D3DTEXF_LINEAR);
    C.r_End();return ref_selement(Device.Resources->_CreateElement(output));
}
static bool lua_pass_same(const ref_selement& a,const ref_selement& b)
{
    if(!a||!b||a->passes.size()!=1||b->passes.size()!=1)return false;
    SPass* x=a->passes[0]._get();SPass* y=b->passes[0]._get();
    return x->ps==y->ps&&x->vs==y->vs&&x->constants&&y->constants&&x->constants->equal(*y->constants)&&
        x->state&&y->state&&x->state->state_code.equal(y->state->state_code)&&x->T&&y->T&&x->T->equal(*y->T);
}
static void lua_pass_matrix(lua_State* L,xrR1StaticEnvironment& environment)
{
    const bool fog[11]={true,false,true,false,true,false,false,true,false,false,true};
    for(u32 id=0;id<11;++id){
        char namesp[64],path[160];sprintf_s(namesp,"owned_pass_%02u",id);sprintf_s(path,"game:\\shaders\\r1\\owned_pass_%02u.lua",id);
        bool good=Script::bfLoadFileIntoNamespace(L,path,namesp,true);ref_shader first,second;
        if(good){first=Device.Resources->_lua_Create(namesp,"$user$ff_pass");second=Device.Resources->_lua_Create(namesp,"$user$ff_pass");}
        ref_selement expected=lua_pass_reference(id,fog[id]);
        good=good&&first&&second&&first==second&&lua_pass_same(first->E[0],expected)&&lua_pass_same(first->E[1],expected);
        const int top=lua_gettop(L);lua_getglobal(L,namesp);lua_getfield(L,-1,"hits");const int hits=int(lua_tointeger(L,-1));lua_settop(L,top);good=good&&hits==4;
        const SPass* pass=first&&first->E[0]&&!first->E[0]->passes.empty()?first->E[0]->passes[0]._get():NULL;
        char row[256];sprintf_s(row,"LUA_PASS_CASE cycle=%u id=%u pass=%u hits=%d cache=%u expected_fog=%u ps=%s\n",cycle,id,good?1u:0u,hits,first&&second&&first==second?1u:0u,fog[id]?1u:0u,pass&&pass->ps?pass->ps->cName.c_str():"none");append(row);
        if(pass){
            for(u32 i=0;i<pass->state->state_code.command_count_xbox();++i){xr_r1_state_command cmd;const bool read=pass->state->state_code.command_xbox(i,&cmd);good=good&&read;if(!read)continue;
                sprintf_s(row,"LUA_PASS_STATE cycle=%u id=%u index=%u type=%u a=%08x b=%08x c=%08x\n",cycle,id,i,cmd.type,cmd.v1,cmd.v2,cmd.v3);append(row);}
            for(u32 i=0;i<pass->T->size();++i){const std::pair<u32,ref_texture>& texture=(*pass->T)[i];sprintf_s(row,"LUA_PASS_TEXTURE cycle=%u id=%u index=%u slot=%u name=%s\n",cycle,id,i,texture.first,texture.second->cName.c_str());append(row);}
            for(u32 i=0;i<pass->constants->table.size();++i){const R_constant* c=pass->constants->table[i]._get();const bool env=c->handler==static_cast<R_constant_setup*>(&environment);
                const u32 ps=(c->destination&RC_dest_pixel)?u32(c->ps.index):u32(-1),vs=(c->destination&RC_dest_vertex)?u32(c->vs.index):u32(-1),sampler=c->type==RC_sampler?u32(c->samp.index):u32(-1);
                sprintf_s(row,"LUA_PASS_CONSTANT cycle=%u id=%u name=%s type=%u destination=%u ps=%u vs=%u sampler=%u handler=%u environment=%u\n",cycle,id,c->name.c_str(),u32(c->type),u32(c->destination),ps,vs,sampler,c->handler?1u:0u,env?1u:0u);append(row);
                if(!strcmp(c->name.c_str(),"fog_color"))good=good&&env;
            }
        }
        ++lua_pass_matrix_cases;lua_pass_matrix_valid=lua_pass_matrix_valid&&good;
    }
}
