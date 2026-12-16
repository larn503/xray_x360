#ifndef _XBOX
#error Native renderer Lua pass commands are Xbox-only
#endif

// The PC records FOGENABLE after begin(). Xenos needs that final choice when
// compiling the PS and reflecting its registers. Record only pass operations;
// Lua executes once, and element flags/log calls retain their immediate path.
class renderer_lua_pass_xbox
{
public:
    enum operation { begin_pass, depth, blend_mode, alpha_ref, sampler,
        texture, project, address, filter, filter_min, filter_mip, filter_mag };
private:
    struct program {
        shared_str vs,ps;
        bool fog;
        program(LPCSTR v,LPCSTR p):vs(v),ps(p),fog(true) {}
    };
    struct command {
        operation op;
        u32 slot,a,b,c;
        shared_str text;
        command(operation kind,u32 index,u32 x,u32 y,u32 z,LPCSTR name):
            op(kind),slot(index),a(x),b(y),c(z),text(name) {}
    };
    CBlender_Compile* compiler;
    xr_vector<program> programs;
    xr_vector<command> commands;
    xr_vector<u32> stages;
    void require_pass() const {
        R_ASSERT2(!programs.empty(),"Native renderer Lua pass command requires begin");
    }
public:
    explicit renderer_lua_pass_xbox(CBlender_Compile* owner):compiler(owner) {}
    void begin(LPCSTR vs,LPCSTR ps) {
        R_ASSERT2(vs&&ps,"Native renderer Lua begin requires shader names");
        const u32 id=u32(programs.size());programs.push_back(program(vs,ps));
        commands.push_back(command(begin_pass,id,0,0,0,NULL));
    }
    void fog(bool enabled) { require_pass();programs.back().fog=enabled; }
    void state(operation op,u32 a,u32 b=0,u32 c=0) {
        require_pass();commands.push_back(command(op,0,a,b,c,NULL));
    }
    u32 add_sampler(LPCSTR name) {
        require_pass();R_ASSERT2(name,"Native renderer Lua sampler requires a name");
        const u32 id=u32(stages.size());stages.push_back(u32(-1));
        commands.push_back(command(sampler,id,0,0,0,name));return id;
    }
    void sample(operation op,u32 id,u32 a=0,u32 b=0,u32 c=0,LPCSTR name=NULL) {
        R_ASSERT2(id<stages.size(),"Native renderer Lua sampler handle is invalid");
        commands.push_back(command(op,id,a,b,c,name));
    }
    void finish() {
        require_pass();
        for(u32 i=0;i<commands.size();++i){
            const command& cmd=commands[i];
            switch(cmd.op){
            case begin_pass: {
                const program& p=programs[cmd.slot];
                compiler->r_Pass(p.vs.c_str(),p.ps.c_str(),p.fog);break;
            }
            case depth:compiler->PassSET_ZB(cmd.a,cmd.b);break;
            case blend_mode:compiler->PassSET_ablend_mode(cmd.a,cmd.b,cmd.c);break;
            case alpha_ref:compiler->PassSET_ablend_aref(cmd.a,cmd.b);break;
            case sampler:stages[cmd.slot]=compiler->r_Sampler(cmd.text.c_str(),0);break;
            default: {
                R_ASSERT(cmd.slot<stages.size());const u32 stage=stages[cmd.slot];
                // Match adopt_sampler's existing absent-constant no-op. A
                // copied handle keeps this resolved numeric slot across begin.
                if(stage==u32(-1))break;
                switch(cmd.op){
                case texture:compiler->i_Texture(stage,cmd.text.c_str());break;
                case project:compiler->i_Projective(stage,cmd.a!=0);break;
                case address:compiler->i_Address(stage,cmd.a);break;
                case filter:compiler->i_Filter(stage,cmd.a,cmd.b,cmd.c);break;
                case filter_min:compiler->i_Filter_Min(stage,cmd.a);break;
                case filter_mip:compiler->i_Filter_Mip(stage,cmd.a);break;
                case filter_mag:compiler->i_Filter_Mag(stage,cmd.a);break;
                default:FATAL("Unknown native renderer Lua pass operation");break;
                }
                break;
            }
            }
        }
    }
};

class adopt_sampler
{
    renderer_lua_pass_xbox* pass;
    u32 slot;
    void sample(renderer_lua_pass_xbox::operation op,u32 a=0,u32 b=0,u32 c=0,LPCSTR text=NULL) {
        pass->sample(op,slot,a,b,c,text);
    }
public:
    adopt_sampler(renderer_lua_pass_xbox* owner,u32 index):pass(owner),slot(index) {}
    adopt_sampler(const adopt_sampler& other):pass(other.pass),slot(other.slot) {}
    adopt_sampler& _texture(LPCSTR name) { sample(renderer_lua_pass_xbox::texture,0,0,0,name);return *this; }
    adopt_sampler& _projective(bool enabled) { sample(renderer_lua_pass_xbox::project,enabled);return *this; }
    adopt_sampler& _clamp() { sample(renderer_lua_pass_xbox::address,D3DTADDRESS_CLAMP);return *this; }
    adopt_sampler& _wrap() { sample(renderer_lua_pass_xbox::address,D3DTADDRESS_WRAP);return *this; }
    adopt_sampler& _mirror() { sample(renderer_lua_pass_xbox::address,D3DTADDRESS_MIRROR);return *this; }
    adopt_sampler& _f_anisotropic() { sample(renderer_lua_pass_xbox::filter,D3DTEXF_ANISOTROPIC,D3DTEXF_LINEAR,D3DTEXF_ANISOTROPIC);return *this; }
    adopt_sampler& _f_trilinear() { sample(renderer_lua_pass_xbox::filter,D3DTEXF_LINEAR,D3DTEXF_LINEAR,D3DTEXF_LINEAR);return *this; }
    adopt_sampler& _f_bilinear() { sample(renderer_lua_pass_xbox::filter,D3DTEXF_LINEAR,D3DTEXF_POINT,D3DTEXF_LINEAR);return *this; }
    adopt_sampler& _f_linear() { sample(renderer_lua_pass_xbox::filter,D3DTEXF_LINEAR,D3DTEXF_NONE,D3DTEXF_LINEAR);return *this; }
    adopt_sampler& _f_none() { sample(renderer_lua_pass_xbox::filter,D3DTEXF_POINT,D3DTEXF_NONE,D3DTEXF_POINT);return *this; }
    adopt_sampler& _fmin_none() { sample(renderer_lua_pass_xbox::filter_min,D3DTEXF_NONE);return *this; }
    adopt_sampler& _fmin_point() { sample(renderer_lua_pass_xbox::filter_min,D3DTEXF_POINT);return *this; }
    adopt_sampler& _fmin_linear() { sample(renderer_lua_pass_xbox::filter_min,D3DTEXF_LINEAR);return *this; }
    adopt_sampler& _fmin_aniso() { sample(renderer_lua_pass_xbox::filter_min,D3DTEXF_ANISOTROPIC);return *this; }
    adopt_sampler& _fmip_none() { sample(renderer_lua_pass_xbox::filter_mip,D3DTEXF_NONE);return *this; }
    adopt_sampler& _fmip_point() { sample(renderer_lua_pass_xbox::filter_mip,D3DTEXF_POINT);return *this; }
    adopt_sampler& _fmip_linear() { sample(renderer_lua_pass_xbox::filter_mip,D3DTEXF_LINEAR);return *this; }
    adopt_sampler& _fmag_none() { sample(renderer_lua_pass_xbox::filter_mag,D3DTEXF_NONE);return *this; }
    adopt_sampler& _fmag_point() { sample(renderer_lua_pass_xbox::filter_mag,D3DTEXF_POINT);return *this; }
    adopt_sampler& _fmag_linear() { sample(renderer_lua_pass_xbox::filter_mag,D3DTEXF_LINEAR);return *this; }
};

class adopt_compiler
{
    CBlender_Compile* C;
    renderer_lua_pass_xbox* pass;
public:
    adopt_compiler(CBlender_Compile* owner,renderer_lua_pass_xbox* pending):C(owner),pass(pending) {}
    adopt_compiler(const adopt_compiler& other):C(other.C),pass(other.pass) {}
    adopt_compiler& _options(int priority,bool sorted) { C->SetParams(priority,sorted);return *this; }
    adopt_compiler& _o_emissive(bool enabled) { C->SH->flags.bEmissive=enabled;return *this; }
    adopt_compiler& _o_distort(bool enabled) { C->SH->flags.bDistort=enabled;return *this; }
    adopt_compiler& _o_wmark(bool enabled) { C->SH->flags.bWmark=enabled;return *this; }
    adopt_compiler& _pass(LPCSTR vs,LPCSTR ps) { pass->begin(vs,ps);return *this; }
    adopt_compiler& _fog(bool enabled) { pass->fog(enabled);return *this; }
    adopt_compiler& _ZB(bool test,bool write) { pass->state(renderer_lua_pass_xbox::depth,test,write);return *this; }
    adopt_compiler& _blend(bool enabled,u32 src,u32 dst) { pass->state(renderer_lua_pass_xbox::blend_mode,enabled,src,dst);return *this; }
    adopt_compiler& _aref(bool enabled,u32 reference) { pass->state(renderer_lua_pass_xbox::alpha_ref,enabled,reference);return *this; }
    adopt_sampler _sampler(LPCSTR name) { return adopt_sampler(pass,pass->add_sampler(name)); }
};
