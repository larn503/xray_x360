#include "../../xrCore/xrCore.h"
#define ENGINE_API
#include "../tss_def.h"
#include "r1_ff_pixel.h"

#ifdef _XBOX
namespace {
bool reject(xr_r1_ff_error* e,unsigned code,unsigned stage,unsigned field,unsigned value)
{
    if(e){e->code=code;e->stage=stage;e->field=field;e->value=value;}return false;
}
}
bool xr_r1_ff_pixel_capture(const SimulatorStates& states,
    const unsigned (&textures)[8],xr_r1_ff_pixel* output,xr_r1_ff_error* e)
{
    if(!output)return reject(e,xr_r1_ff_error::null_argument,0,0,0);
    xr_r1_ff_pixel r;xr_r1_ff_pixel_defaults(r);
    for(unsigned i=0;i<8;++i)r.stages[i].texture=textures[i];
    for(u32 i=0;i<states.command_count_xbox();++i){
        xr_r1_state_command c;
        if(!states.command_xbox(i,&c))return reject(e,xr_r1_ff_error::bad_state,0,i,0);
        switch(c.type){
        case xr_r1_state_command::render_state:case xr_r1_state_command::sampler_state:break;
        case xr_r1_state_command::texture_factor:r.factor=c.v1;break;
        case xr_r1_state_command::texture_stage:{
            // PassEnd records a terminating ninth DISABLE after eight stages.
            if(c.v1==8&&(c.v2==D3DTSS_COLOROP||c.v2==D3DTSS_ALPHAOP)&&c.v3==D3DTOP_DISABLE)break;
            if(c.v1>=8)return reject(e,xr_r1_ff_error::bad_stage,c.v1,c.v2,c.v3);
            xr_r1_ff_stage& s=r.stages[c.v1];
            switch(c.v2){
            case D3DTSS_COLOROP:s.color_op=c.v3;break;
            case D3DTSS_ALPHAOP:s.alpha_op=c.v3;break;
            case D3DTSS_COLORARG0:s.color_arg[0]=c.v3;break;
            case D3DTSS_COLORARG1:s.color_arg[1]=c.v3;break;
            case D3DTSS_COLORARG2:s.color_arg[2]=c.v3;break;
            case D3DTSS_ALPHAARG0:s.alpha_arg[0]=c.v3;break;
            case D3DTSS_ALPHAARG1:s.alpha_arg[1]=c.v3;break;
            case D3DTSS_ALPHAARG2:s.alpha_arg[2]=c.v3;break;
            case D3DTSS_TEXCOORDINDEX:s.texcoord_index=c.v3;break;
            case D3DTSS_TEXTURETRANSFORMFLAGS:s.transform_flags=c.v3;break;
            case D3DTSS_RESULTARG:
                if(c.v3!=D3DTA_CURRENT)return reject(e,xr_r1_ff_error::bad_state,c.v1,c.v2,c.v3);
                break;
            default:return reject(e,xr_r1_ff_error::bad_state,c.v1,c.v2,c.v3);
            }
        }break;
        default:return reject(e,xr_r1_ff_error::bad_state,0,c.type,0);
        }
    }
    if(!xr_r1_ff_pixel_validate(&r,NULL,e))return false;
    *output=r;return true;
}
#endif
