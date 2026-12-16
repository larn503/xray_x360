#pragma once
#include "../../xr_3da/xrRender_R1/r1_ff_pixel.h"

static const unsigned ff_modes=38;
static void ff_pair(xr_r1_ff_stage& s,unsigned op,unsigned a1,unsigned a2,unsigned a0=D3DTA_CURRENT)
{
    s.color_op=s.alpha_op=op;
    s.color_arg[0]=s.alpha_arg[0]=a0;
    s.color_arg[1]=s.alpha_arg[1]=a1;
    s.color_arg[2]=s.alpha_arg[2]=a2;
}
static void ff_recipe(unsigned mode,xr_r1_ff_pixel& r)
{
    xr_r1_ff_pixel_defaults(r);r.factor=0x6ba1d34f;
    for(unsigned i=0;i<8;++i){r.stages[i].texture=xr_r1_ff_stage::texture_2d;r.stages[i].texcoord_index=0;}
    const unsigned ops[10]={D3DTOP_SELECTARG1,D3DTOP_SELECTARG2,D3DTOP_MODULATE,
        D3DTOP_MODULATE2X,D3DTOP_MODULATE4X,D3DTOP_ADD,D3DTOP_BLENDDIFFUSEALPHA,
        D3DTOP_BLENDTEXTUREALPHA,D3DTOP_DOTPRODUCT3,D3DTOP_MULTIPLYADD};
    if(mode<10){ff_pair(r.stages[0],ops[mode],D3DTA_TEXTURE,D3DTA_DIFFUSE,D3DTA_TFACTOR);return;}
    switch(mode){
    case 30:case 31:case 32:case 33:case 34:case 35:case 36:case 37:{
        r.factor=0x3bb4e82a;const unsigned n=(mode==31||mode==34)?1:0;
        if(n)ff_pair(r.stages[0],D3DTOP_MODULATE,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        xr_r1_ff_stage& s=r.stages[n];s.texture=xr_r1_ff_stage::null_binding;
        ff_pair(s,D3DTOP_SELECTARG1,D3DTA_DIFFUSE,D3DTA_CURRENT);
        if(mode==30||mode==31)ff_pair(s,D3DTOP_MODULATE,D3DTA_TEXTURE,D3DTA_CURRENT);
        if(mode==32||mode==33){s.alpha_arg[1]=D3DTA_TEXTURE;s.alpha_op=mode==32?D3DTOP_SELECTARG1:D3DTOP_MODULATE;}
        if(mode==34){s.alpha_op=D3DTOP_BLENDTEXTUREALPHA;s.alpha_arg[1]=D3DTA_TFACTOR;}
        if(mode==35){s.color_op=D3DTOP_SELECTARG2;s.color_arg[1]=D3DTA_TEXTURE;s.color_arg[2]=D3DTA_DIFFUSE;}
        if(mode==36)s.color_op=D3DTOP_BLENDTEXTUREALPHA;
        if(mode==37){s.color_op=D3DTOP_DOTPRODUCT3;s.color_arg[2]=D3DTA_TFACTOR;s.alpha_arg[1]=D3DTA_TEXTURE;}
        if(mode!=37){xr_r1_ff_stage& sentinel=r.stages[n+1];ff_pair(sentinel,D3DTOP_ADD,D3DTA_CURRENT,D3DTA_TFACTOR);sentinel.alpha_op=D3DTOP_MODULATE;}
    }break;
    case 10: // Actual Blur ordering and immutable packed factor.
        r.factor=0x7f7f7f7f;
        ff_pair(r.stages[0],D3DTOP_MODULATE,D3DTA_TEXTURE,D3DTA_TFACTOR);
        r.stages[0].alpha_op=D3DTOP_SELECTARG1;
        ff_pair(r.stages[1],D3DTOP_MULTIPLYADD,D3DTA_TEXTURE,D3DTA_TFACTOR,D3DTA_CURRENT);
        r.stages[1].alpha_op=D3DTOP_SELECTARG1;r.stages[1].alpha_arg[1]=D3DTA_CURRENT;break;
    case 11: // Actual Screen_GRAY color/alpha ADD then signed DOT3.
        r.factor=0x00b5ff86;
        ff_pair(r.stages[0],D3DTOP_ADD,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        ff_pair(r.stages[1],D3DTOP_DOTPRODUCT3,D3DTA_CURRENT,D3DTA_TFACTOR);break;
    case 12:
        ff_pair(r.stages[0],D3DTOP_SELECTARG1,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        r.stages[0].alpha_arg[1]=D3DTA_CURRENT;break;
    case 13:
        ff_pair(r.stages[0],D3DTOP_MODULATE,D3DTA_TEXTURE|D3DTA_COMPLEMENT|D3DTA_ALPHAREPLICATE,D3DTA_TFACTOR);
        r.stages[0].alpha_arg[1]=D3DTA_TEXTURE|D3DTA_COMPLEMENT;break;
    case 14:
        ff_pair(r.stages[0],D3DTOP_ADD,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        ff_pair(r.stages[1],D3DTOP_MODULATE,D3DTA_CURRENT,D3DTA_TFACTOR);break;
    case 15:
        ff_pair(r.stages[0],D3DTOP_DOTPRODUCT3,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        ff_pair(r.stages[1],D3DTOP_SELECTARG1,D3DTA_CURRENT|D3DTA_COMPLEMENT,D3DTA_DIFFUSE);break;
    case 16:
        for(unsigned i=0;i<8;++i)ff_pair(r.stages[i],D3DTOP_BLENDDIFFUSEALPHA,D3DTA_TEXTURE,D3DTA_CURRENT);break;
    case 17:r.stages[0].color_op=r.stages[0].alpha_op=D3DTOP_DISABLE;break;
    case 18:ff_pair(r.stages[0],D3DTOP_SELECTARG1,D3DTA_TFACTOR,D3DTA_DIFFUSE);break;
    case 19:ff_pair(r.stages[0],D3DTOP_SELECTARG1,D3DTA_SPECULAR,D3DTA_DIFFUSE);break;
    case 20:
        ff_pair(r.stages[0],D3DTOP_SELECTARG1,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        r.stages[0].alpha_op=D3DTOP_DOTPRODUCT3;
        r.stages[0].alpha_arg[1]=D3DTA_SPECULAR;r.stages[0].alpha_arg[2]=D3DTA_TFACTOR;break;
    case 21:
        ff_pair(r.stages[0],D3DTOP_SELECTARG1,D3DTA_DIFFUSE,D3DTA_CURRENT);
        r.stages[0].alpha_arg[1]=D3DTA_TFACTOR;r.stages[0].texture=xr_r1_ff_stage::no_texture;break;
    case 22:
        ff_pair(r.stages[0],D3DTOP_SELECTARG1,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        ff_pair(r.stages[2],D3DTOP_ADD,D3DTA_TEXTURE,D3DTA_TFACTOR);break;
    case 24:case 25:
        ff_pair(r.stages[0],D3DTOP_SELECTARG1,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        r.stages[0].alpha_op=D3DTOP_DOTPRODUCT3;r.stages[0].alpha_arg[2]=mode==24?D3DTA_DIFFUSE:D3DTA_TFACTOR;break;
    case 26:case 27:case 28:case 29:
        ff_pair(r.stages[0],D3DTOP_DOTPRODUCT3,D3DTA_TEXTURE,D3DTA_DIFFUSE);
        r.stages[0].alpha_arg[1]=mode==27?D3DTA_SPECULAR:D3DTA_TFACTOR;
        r.stages[0].alpha_arg[2]=mode==27?D3DTA_TFACTOR:D3DTA_DIFFUSE;
        r.stages[0].alpha_op=mode==26?D3DTOP_SELECTARG1:mode==27?D3DTOP_DOTPRODUCT3:mode==28?D3DTOP_MODULATE:D3DTOP_SELECTARG2;break;
    case 23:
        ff_pair(r.stages[0],D3DTOP_ADD,D3DTA_TEXTURE|D3DTA_COMPLEMENT,D3DTA_CURRENT|D3DTA_ALPHAREPLICATE);
        r.stages[0].alpha_arg[2]=D3DTA_CURRENT|D3DTA_COMPLEMENT;break;
    }
}
