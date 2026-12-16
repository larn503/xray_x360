#include "../../xr_3da/stdafx.h"
#include "../../xr_3da/blenders/Blender_Recorder.h"

// Diagnostic values from the full engine compilation profile. These do not
// replace any renderer method; the fixture must match before calling the owner.
extern "C" u32 xr_r1_pass_owner_abi_xbox(u32 index)
{
    switch(index) {
    case 0: return sizeof(CBlender_Compile);
    case 1: return sizeof(ShaderElement);
    case 2: return sizeof(CSimulator);
    case 3: return __alignof(CBlender_Compile);
    default: return u32(-1);
    }
}
