#include "stdafx.h"
#ifndef _XBOX
#error Native video-mode ownership requires the Xbox build
#endif

namespace {
// Borrowed for the title lifetime. Matches CHW::selectResolution in HW_xbox.inl.
xr_token native_video_modes[]={{"1280x720",0},{NULL,-1}};
}
xr_token* vid_mode_token=native_video_modes;
