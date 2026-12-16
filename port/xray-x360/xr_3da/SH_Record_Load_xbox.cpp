#include "stdafx.h"
#include "shader_waveform_le.h"

#ifdef _XBOX
void	CConstant::Load	(IReader* fs)
{
    xr_shader_constant_fields fields;
    if(!fs||!xr_read_shader_constant_le(*fs,&fields)){FATAL("Invalid PC shader constant record");return;}
    WaveForm* waves[]={&_R,&_G,&_B,&_A};
    for(unsigned i=0;i<4;++i){waves[i]->F=(WaveForm::EFunction)fields.waves[i].function;CopyMemory(waves[i]->arg,fields.waves[i].arguments,16);}
    dwMode=modeWaveForm;

}

void CMatrix::Load(	IReader* fs )
{
    xr_shader_matrix_fields fields;
    if(!fs||!xr_read_shader_matrix_le(*fs,&fields)){FATAL("Invalid PC shader matrix record");return;}
    WaveForm* waves[]={&scaleU,&scaleV,&rotate,&scrollU,&scrollV};
    for(unsigned i=0;i<5;++i){waves[i]->F=(WaveForm::EFunction)fields.waves[i].function;CopyMemory(waves[i]->arg,fields.waves[i].arguments,16);}
    dwMode=fields.mode;tcm=fields.mask;

}
#endif
