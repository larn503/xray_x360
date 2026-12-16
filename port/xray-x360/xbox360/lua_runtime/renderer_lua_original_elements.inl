// Partial original callback isolation; full selflight _lua_Create is a separate
// retained test. Never replace the full resource material by these elements.
static u32 lua_original_cases=0;
static bool lua_original_valid=true;
static void lua_original_elements(xrR1StaticEnvironment& environment,u32 selection)
{
    const char* callbacks[]={"normal","l_special","l_point","l_spot"};
    const u32 element_ids[]={0,4,2,3};
    const u32 first=selection==4?0:selection==5?2:3;
    const u32 end=selection==4?2:first+1;
    for(u32 id=first;id<end;++id){
        const bool fog=id==0;
        char row[256],phase[80];sprintf_s(phase,"before_selflight_%s",callbacks[id]);native_phase(phase);
        sprintf_s(row,"LUA_ORIGINAL_BEGIN cycle=%u callback=%s\n",cycle,callbacks[id]);append(row);
        write_file("game:\\renderer_original_before.txt",trace,u32(strlen(trace)));
        CBlender_Compile C;C.BT=NULL;C.bEditor=FALSE;C.bDetail=FALSE;
        C.detail_texture=NULL;C.detail_scaler=NULL;C.iElement=element_ids[id];
        C.L_textures.push_back(shared_str("$user$ff_pass"));
        ref_selement actual(C._lua_Compile("selflight",callbacks[id]));
        ref_selement repeated(C._lua_Compile("selflight",callbacks[id]));
        bool good=actual&&actual==repeated&&actual->passes.size()==1;
        if(id<2){
            ShaderElement output;CBlender_Compile direct;direct.SH=&output;direct.BT=NULL;
            direct.bEditor=FALSE;direct.bDetail=FALSE;direct.detail_texture=NULL;direct.detail_scaler=NULL;
            direct.r_Pass("simple","simple",fog);direct.r_Sampler("s_base","$user$ff_pass");direct.r_End();
            ref_selement expected(Device.Resources->_CreateElement(output));
            good=good&&lua_pass_same(actual,expected);
        }
        SPass* pass=actual&&!actual->passes.empty()?actual->passes[0]._get():NULL;
        sprintf_s(row,"LUA_ORIGINAL_CASE cycle=%u callback=%s pass=%u cache=%u ps=%s textures=%u constants=%u\n",cycle,callbacks[id],good?1u:0u,actual&&actual==repeated?1u:0u,pass&&pass->ps?pass->ps->cName.c_str():"none",pass&&pass->T?u32(pass->T->size()):0,pass&&pass->constants?u32(pass->constants->table.size()):0);append(row);
        if(pass&&pass->constants)for(u32 i=0;i<pass->constants->table.size();++i){
            const R_constant* constant=pass->constants->table[i]._get();
            const bool env=constant->handler==static_cast<R_constant_setup*>(&environment);
            sprintf_s(row,"LUA_ORIGINAL_CONSTANT cycle=%u callback=%s name=%s type=%u destination=%u handler=%u environment=%u\n",cycle,callbacks[id],constant->name.c_str(),u32(constant->type),u32(constant->destination),constant->handler?1u:0u,env?1u:0u);append(row);
            if(!strcmp(constant->name.c_str(),"fog_color"))good=good&&fog&&env;
        }
        ++lua_original_cases;lua_original_valid=lua_original_valid&&good;
        write_file("game:\\renderer_original_after.txt",trace,u32(strlen(trace)));
    }
}
