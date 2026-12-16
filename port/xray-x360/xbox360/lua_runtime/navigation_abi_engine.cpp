#include "../../xr_3da/stdafx.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
extern "C" void navigation_engine_abi(u32* values){
    values[0]=sizeof(xrRuntimeGraphics);values[1]=__alignof(xrRuntimeGraphics);
    values[2]=sizeof(xrR1StaticScene);values[3]=__alignof(xrR1StaticScene);
}
