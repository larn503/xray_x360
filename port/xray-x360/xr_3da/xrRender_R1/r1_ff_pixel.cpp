#include "r1_ff_pixel.h"
#include <stdio.h>
#include <string.h>

namespace {
bool fail(xr_r1_ff_error* e,unsigned code,unsigned stage=0,unsigned field=0,unsigned value=0)
{
    if(e){e->code=code;e->stage=stage;e->field=field;e->value=value;}
    return false;
}
unsigned operands(unsigned op)
{
    switch(op){
    case D3DTOP_DISABLE:return 0;
    case D3DTOP_SELECTARG1:return 2; // bit index is ARG number
    case D3DTOP_SELECTARG2:return 4;
    case D3DTOP_MODULATE:case D3DTOP_MODULATE2X:case D3DTOP_MODULATE4X:
    case D3DTOP_ADD:case D3DTOP_BLENDDIFFUSEALPHA:case D3DTOP_BLENDTEXTUREALPHA:
    case D3DTOP_DOTPRODUCT3:return 6;
    case D3DTOP_MULTIPLYADD:return 7;
    default:return 0xffffffff;
    }
}
bool argument_valid(unsigned arg)
{
    if(arg&~(D3DTA_SELECTMASK|D3DTA_COMPLEMENT|D3DTA_ALPHAREPLICATE))return false;
    switch(arg&D3DTA_SELECTMASK){
    case D3DTA_CURRENT:case D3DTA_DIFFUSE:case D3DTA_TEXTURE:
    case D3DTA_TFACTOR:case D3DTA_SPECULAR:return true;
    default:return false;
    }
}
bool needs_texture(unsigned op,const unsigned* args)
{
    if(op==D3DTOP_BLENDTEXTUREALPHA)return true;
    const unsigned used=operands(op);
    for(unsigned i=0;i<3;++i)if((used&(1<<i))&&(args[i]&D3DTA_SELECTMASK)==D3DTA_TEXTURE)return true;
    return false;
}
struct writer {
    char data[16384];unsigned length;bool good;
    writer():length(0),good(true){data[0]=0;}
    void append(const char* text){
        const size_t n=strlen(text);
        if(n>=sizeof(data)-length){good=false;return;}
        memcpy(data+length,text,n+1);length+=unsigned(n);
    }
};
void argument(char (&text)[128],unsigned arg,unsigned stage)
{
    char base[32];
    switch(arg&D3DTA_SELECTMASK){
    case D3DTA_CURRENT:strcpy_s(base,"cur");break;
    case D3DTA_DIFFUSE:strcpy_s(base,"i.d");break;
    case D3DTA_SPECULAR:strcpy_s(base,"i.s");break;
    case D3DTA_TFACTOR:strcpy_s(base,"factor");break;
    default:sprintf_s(base,"t%u",stage);break; // validated TEXTURE
    }
    sprintf_s(text,"%s(%s)%s%s",arg&D3DTA_COMPLEMENT?"(1.0-":"(",base,
        arg&D3DTA_ALPHAREPLICATE?".aaaa":"", ")");
}
void operation(char (&text)[640],unsigned op,const unsigned* args,unsigned stage)
{
    char a[3][128];for(unsigned i=0;i<3;++i)argument(a[i],args[i],stage);
    switch(op){
    case D3DTOP_SELECTARG1:sprintf_s(text,"%s",a[1]);break;
    case D3DTOP_SELECTARG2:sprintf_s(text,"%s",a[2]);break;
    case D3DTOP_MODULATE:sprintf_s(text,"(%s*%s)",a[1],a[2]);break;
    case D3DTOP_MODULATE2X:sprintf_s(text,"(2.0*%s*%s)",a[1],a[2]);break;
    case D3DTOP_MODULATE4X:sprintf_s(text,"(4.0*%s*%s)",a[1],a[2]);break;
    case D3DTOP_ADD:sprintf_s(text,"(%s+%s)",a[1],a[2]);break;
    case D3DTOP_BLENDDIFFUSEALPHA:sprintf_s(text,"lerp(%s,%s,i.d.a)",a[2],a[1]);break;
    case D3DTOP_BLENDTEXTUREALPHA:sprintf_s(text,"lerp(%s,%s,t%u.a)",a[2],a[1],stage);break;
    case D3DTOP_DOTPRODUCT3:sprintf_s(text,"(dot((%s).rgb*2.0-1.0,(%s).rgb*2.0-1.0)).xxxx",a[1],a[2]);break;
    // The actual recorder's third SetColor3 argument becomes COLORARG0.
    case D3DTOP_MULTIPLYADD:sprintf_s(text,"(%s+%s*%s)",a[0],a[1],a[2]);break;
    default:text[0]=0;break; // validate() rejects this before generation
    }
}
}

void xr_r1_ff_pixel_defaults(xr_r1_ff_pixel& r)
{
    memset(&r,0,sizeof(r));r.factor=0xffffffff;
    for(unsigned i=0;i<8;++i){
        xr_r1_ff_stage& s=r.stages[i];
        s.color_op=i?D3DTOP_DISABLE:D3DTOP_MODULATE;
        s.alpha_op=i?D3DTOP_DISABLE:D3DTOP_SELECTARG1;
        s.color_arg[0]=s.alpha_arg[0]=D3DTA_CURRENT;
        s.color_arg[1]=s.alpha_arg[1]=D3DTA_TEXTURE;
        s.color_arg[2]=s.alpha_arg[2]=D3DTA_CURRENT;
        s.texcoord_index=i;s.transform_flags=D3DTTFF_DISABLE;
    }
}
bool xr_r1_ff_pixel_validate(const xr_r1_ff_pixel* r,xr_r1_ff_usage* usage,xr_r1_ff_error* e)
{
    if(!r)return fail(e,xr_r1_ff_error::null_argument);
    xr_r1_ff_usage result={0,0};bool active=true;
    for(unsigned i=0;i<8;++i){
        const xr_r1_ff_stage& s=r->stages[i];
        if(operands(s.color_op)==0xffffffff)return fail(e,xr_r1_ff_error::bad_operation,i,D3DTSS_COLOROP,s.color_op);
        if(operands(s.alpha_op)==0xffffffff)return fail(e,xr_r1_ff_error::bad_operation,i,D3DTSS_ALPHAOP,s.alpha_op);
        for(unsigned j=0;j<3;++j){
            if(!argument_valid(s.color_arg[j]))return fail(e,xr_r1_ff_error::bad_argument,i,j,s.color_arg[j]);
            if(!argument_valid(s.alpha_arg[j]))return fail(e,xr_r1_ff_error::bad_argument,i,j+3,s.alpha_arg[j]);
        }
        if(s.texture>xr_r1_ff_stage::null_binding)return fail(e,xr_r1_ff_error::bad_texture,i,0,s.texture);
        if(s.color_op==D3DTOP_DISABLE)active=false;
        if(!active)continue; // D3D terminates the entire cascade at COLOROP DISABLE
        if(s.alpha_op==D3DTOP_DISABLE)return fail(e,xr_r1_ff_error::disabled_alpha,i,D3DTSS_ALPHAOP,s.alpha_op);
        // The legacy SDK defines DOT3 as COLOROP-only, producing RGBA. REF
        // confirms that COLOROP DOT3 overrides separate alpha selectors/ops.
        // An isolated ALPHAOP DOT3 has no supported legacy meaning; do not
        // manufacture a portable operation from REF's constant-alpha fallback.
        if(s.alpha_op==D3DTOP_DOTPRODUCT3&&s.color_op!=D3DTOP_DOTPRODUCT3)
            return fail(e,xr_r1_ff_error::bad_operation,i,D3DTSS_ALPHAOP,s.alpha_op);
        if(s.texture==xr_r1_ff_stage::null_binding&&needs_texture(s.color_op,s.color_arg)){
            // Original FFP ends the entire cascade, including alpha, before
            // this stage executes. Do not fabricate a sample or drop a mesh.
            active=false;continue;
        }
        ++result.stages;
        if(needs_texture(s.color_op,s.color_arg)||
            (s.color_op!=D3DTOP_DOTPRODUCT3&&needs_texture(s.alpha_op,s.alpha_arg))){
            if(s.texture==xr_r1_ff_stage::no_texture)return fail(e,xr_r1_ff_error::missing_texture,i);
            if(s.texture!=xr_r1_ff_stage::null_binding)result.texture_mask|=1<<i;
        }
    }
    if(usage)*usage=result;
    if(e)memset(e,0,sizeof(*e));
    return true;
}
bool xr_r1_ff_pixel_source(const xr_r1_ff_pixel* r,char* output,unsigned capacity,xr_r1_ff_usage* usage,xr_r1_ff_error* e)
{
    if(!output)return fail(e,xr_r1_ff_error::null_argument);
    xr_r1_ff_usage used;
    if(!xr_r1_ff_pixel_validate(r,&used,e))return false;
    writer w;char row[2048];
    for(unsigned i=0;i<used.stages;++i)if(used.texture_mask&(1<<i)){
        const char* type=r->stages[i].texture==xr_r1_ff_stage::texture_2d?"sampler2D":
            r->stages[i].texture==xr_r1_ff_stage::texture_cube?"samplerCUBE":"sampler3D";
        sprintf_s(row,"%s tex%u:register(s%u);\n",type,i,i);w.append(row);
    }
    w.append("struct P{float4 d:COLOR0;float4 s:COLOR1;");
    for(unsigned i=0;i<8;++i){sprintf_s(row,"float4 uv%u:TEXCOORD%u;",i,i);w.append(row);}
    w.append("};\nfloat4 main(P i):COLOR0{\nfloat4 cur=i.d;\n");
    sprintf_s(row,"const float4 factor=float4(%u,%u,%u,%u)/255.0;\n",
        (r->factor>>16)&255,(r->factor>>8)&255,r->factor&255,r->factor>>24);w.append(row);
    for(unsigned i=0;i<used.stages;++i){
        if(used.texture_mask&(1<<i)){
            const bool two=r->stages[i].texture==xr_r1_ff_stage::texture_2d;
            const char* op=two?"tex2D":r->stages[i].texture==xr_r1_ff_stage::texture_cube?"texCUBE":"tex3D";
            sprintf_s(row,"float4 t%u=%s(tex%u,i.uv%u.%s);\n",i,op,i,i,two?"xy":"xyz");w.append(row);
        }
        else if(r->stages[i].texture==xr_r1_ff_stage::null_binding&&
            r->stages[i].color_op!=D3DTOP_DOTPRODUCT3&&
            needs_texture(r->stages[i].alpha_op,r->stages[i].alpha_arg)){
            // A continuing NULL stage has no COLOR texture dependency; its
            // explicit texture-alpha input is one. No sampler is created.
            sprintf_s(row,"const float4 t%u=float4(1,1,1,1);\n",i);w.append(row);
        }
        char color[640],alpha[640];operation(color,r->stages[i].color_op,r->stages[i].color_arg,i);
        if(r->stages[i].color_op==D3DTOP_DOTPRODUCT3){
            sprintf_s(row,"cur=saturate(%s);\n",color);w.append(row);continue;
        }
        operation(alpha,r->stages[i].alpha_op,r->stages[i].alpha_arg,i);
        // Both operations read the previous CURRENT before either result commits.
        sprintf_s(row,"float4 rgb%u=saturate(%s);\nfloat4 a%u=saturate(%s);\ncur=float4(rgb%u.rgb,a%u.a);\n",i,color,i,alpha,i,i);w.append(row);
    }
    w.append("return cur;}\n");
    if(!w.good||capacity<=w.length)return fail(e,xr_r1_ff_error::small_buffer,0,0,w.length+1);
    memcpy(output,w.data,w.length+1);if(usage)*usage=used;
    return true;
}
HRESULT xr_r1_ff_pixel_compile(const xr_r1_ff_pixel* r,ID3DXBuffer** code,ID3DXBuffer** errors,xr_r1_ff_error* e)
{
    if(!code){fail(e,xr_r1_ff_error::null_argument);return E_INVALIDARG;}
    *code=NULL;if(errors)*errors=NULL;
    char source[16384];
    if(!xr_r1_ff_pixel_source(r,source,sizeof(source),NULL,e))return E_INVALIDARG;
    return D3DXCompileShader(source,unsigned(strlen(source)),NULL,NULL,"main","ps_3_0",
        D3DXSHADER_PACKMATRIX_ROWMAJOR,code,errors,NULL);
}
