#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "blenders\Blender_Recorder.h"

void CBlender_Compile::i_Projective(u32 stage, bool projected)
{
    // A programmable shader needs no PC texture-transform disable command.
    // Preserve projected requests for explicit rejection by Xbox state replay.
    if (projected)
        RS.SetTSS(stage, D3DTSS_TEXTURETRANSFORMFLAGS,
            D3DTTFF_DISABLE | D3DTTFF_PROJECTED);
}
#endif
