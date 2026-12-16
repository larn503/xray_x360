#include "../../xr_3da/xrGame/stdafx.h"
#include "../../xr_3da/xrGame/level_graph.h"
#include "../../xr_3da/xrGame/game_graph.h"
#include "../../xr_3da/xrGame/game_graph_reader_xbox.h"
#include "session_game_graph_values.h"
#include "../../xr_3da/ResourceManager.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"
extern "C" void navigation_engine_abi(u32* values);
int main(){
    u32 engine[4];navigation_engine_abi(engine);
    const u32 game[4]={sizeof(xrRuntimeGraphics),__alignof(xrRuntimeGraphics),sizeof(xrR1StaticScene),__alignof(xrR1StaticScene)};
    bool good=true;for(u32 i=0;i<4;++i)good=good&&engine[i]==game[i];
    char text[256];sprintf_s(text,sizeof(text),"NAV_ABI %s engine_graphics=%u/%u game_graphics=%u/%u engine_scene=%u/%u game_scene=%u/%u\n",good?"PASS":"FAIL",engine[0],engine[1],game[0],game[1],engine[2],engine[3],game[2],game[3]);
    HANDLE file=CreateFileA("game:\\navigation_abi.txt",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);if(file==INVALID_HANDLE_VALUE)return 20;DWORD written=0;const DWORD size=DWORD(strlen(text));const bool saved=WriteFile(file,text,size,&written,NULL)&&written==size;CloseHandle(file);return !saved?21:good?0:7;
}
