// Private observer of the real Windows engine/R1 startup and shutdown.
#include "stdafx.h"
#if defined(_XBOX) || !defined(_WIN32)
#error Windows engine observer only
#endif
#include "ResourceManager.h"
#include "IGame_Persistent.h"
#include <stdio.h>
static FILE* ov_output=NULL;
static void ov_trace(LPCSTR text){if(ov_output){fputs(text,ov_output);fflush(ov_output);}}
#include "session_overdraw_cases.inl"

namespace {
class overdraw_observer : public pureFrame {
public:
    DWORD started;
    u32 frames,elements;
    bool valid,inspected,requested_quit;
    overdraw_observer():started(0),frames(0),elements(0),valid(true),inspected(false),requested_quit(false) {}
    void quit(bool good){valid=valid&&good;requested_quit=true;PostQuitMessage(0);}
    virtual void OnFrame(){
        if(requested_quit)return;
        if(GetTickCount()-started>120000){quit(false);return;}
        if(!Device.b_is_Ready||!Device.Resources||!g_pGamePersistent)return;
        ++frames;
        if(!inspected){
            inspected=true;ov_trace("WINDOWS_OVERDRAW_READY device=1 resources=1 persistent=1\n");
            for(u32 i=0;i<3;++i){char file[128];sprintf_s(file,"overdraw_c0_case%u.bmp",i);
                valid=ov_case(i==1?2:1,i==2?255:0,file)&&valid;++elements;}
        }
        if(frames==60)quit(inspected&&elements==3);
    }
};
overdraw_observer& observer(){static overdraw_observer value;return value;}
}
void owned_windows_renderer_begin()
{
    ov_output=fopen("renderer_overdraw_reference.txt","wt");
    overdraw_observer& v=observer();v.started=GetTickCount();
    if(!ov_output){v.valid=false;PostQuitMessage(7);return;}
    ov_trace("WINDOWS_OVERDRAW_BEGIN\n");Device.seqFrame.Add(&v,REG_PRIORITY_LOW);
}
void owned_windows_renderer_finish()
{
    overdraw_observer& v=observer();
    const bool good=v.valid&&v.requested_quit&&v.frames==60&&v.elements==3&&Device.Resources==NULL&&g_pGamePersistent==NULL;
    char row[256];sprintf_s(row,"WINDOWS_OVERDRAW_FINISH valid=%u frames=%u elements=%u resources_cleared=%u persistent_cleared=%u\n",good?1u:0u,v.frames,v.elements,Device.Resources==NULL?1u:0u,g_pGamePersistent==NULL?1u:0u);ov_trace(row);
    if(ov_output){fclose(ov_output);ov_output=NULL;}
}
