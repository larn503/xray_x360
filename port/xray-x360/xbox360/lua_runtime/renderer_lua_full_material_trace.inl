// Actual full _lua_Create result, including both original global light helpers.
static u32 lua_full_material_cases=0;
static bool lua_full_material_valid=true;
static void lua_full_material_trace(const ref_shader& material,bool cache)
{
    const char* expected_ps[]={"simple(xbox_fog)","simple(xbox_fog)","add_point","add_spot","simple"};
    const char* expected_vs[]={"simple","simple","simple_point","simple_spot","simple"};
    for(u32 element=0;element<5;++element){
        const ShaderElement* item=material?material->E[element]._get():NULL;
        const SPass* pass=item&&item->passes.size()==1?item->passes[0]._get():NULL;
        const bool good=cache&&pass&&pass->ps&&pass->vs&&
            !strcmp(pass->ps->cName.c_str(),expected_ps[element])&&!strcmp(pass->vs->cName.c_str(),expected_vs[element]);
        char row[256];sprintf_s(row,"LUA_FULL_CASE cycle=%u element=%u pass=%u cache=%u ps=%s vs=%s textures=%u constants=%u\n",cycle,element,good?1u:0u,cache?1u:0u,pass&&pass->ps?pass->ps->cName.c_str():"none",pass&&pass->vs?pass->vs->cName.c_str():"none",pass&&pass->T?u32(pass->T->size()):0,pass&&pass->constants?u32(pass->constants->table.size()):0);append(row);
        if(pass){
            for(u32 i=0;i<pass->T->size();++i){
                const std::pair<u32,ref_texture>& texture=(*pass->T)[i];
                sprintf_s(row,"LUA_FULL_TEXTURE cycle=%u element=%u slot=%u name=%s\n",cycle,element,texture.first,texture.second->cName.c_str());append(row);
            }
            for(u32 i=0;i<pass->constants->table.size();++i){
                const R_constant* constant=pass->constants->table[i]._get();
                const u32 ps=(constant->destination&RC_dest_pixel)?u32(constant->ps.index):u32(-1),vs=(constant->destination&RC_dest_vertex)?u32(constant->vs.index):u32(-1),sampler=constant->type==RC_sampler?u32(constant->samp.index):u32(-1);
                sprintf_s(row,"LUA_FULL_CONSTANT cycle=%u element=%u name=%s type=%u destination=%u ps=%u vs=%u sampler=%u handler=%u\n",cycle,element,constant->name.c_str(),u32(constant->type),u32(constant->destination),ps,vs,sampler,constant->handler?1u:0u);append(row);
            }
            for(u32 i=0;i<pass->state->state_code.command_count_xbox();++i){
                xr_r1_state_command cmd;if(!pass->state->state_code.command_xbox(i,&cmd)){lua_full_material_valid=false;continue;}
                sprintf_s(row,"LUA_FULL_STATE cycle=%u element=%u index=%u type=%u a=%08x b=%08x c=%08x\n",cycle,element,i,cmd.type,cmd.v1,cmd.v2,cmd.v3);append(row);
            }
        }
        ++lua_full_material_cases;lua_full_material_valid=lua_full_material_valid&&good;
    }
}
