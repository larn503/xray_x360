#include "stdafx.h"
#pragma hdrstop

#ifdef _XBOX
#include "SoundRender_CoreX360.h"
#else
#include "SoundRender_CoreA.h"
#include "SoundRender_CoreD.h"
#endif

void CSound_manager_interface::_create		(u64 window)
{
#ifdef _XBOX
    R_ASSERT2(!SoundRender && !Sound,"sound_native_factory_already_created");
    R_ASSERT2(!strstr(Core.Params,"-nosound") && !strstr(Core.Params,"-dsound"),"sound_native_unsupported_backend_option");
    SoundRender=xr_new<CSoundRender_CoreX360>();Sound=SoundRender;
#else
	if (strstr( Core.Params,"-dsound"))
	{
		SoundRenderD	= xr_new<CSoundRender_CoreD>();
		SoundRender		= SoundRenderD;
		Sound			= SoundRender;
	}else{
		SoundRenderA	= xr_new<CSoundRender_CoreA>();
		SoundRender		= SoundRenderA;
		Sound			= SoundRender;
	}
	if (strstr			( Core.Params,"-nosound")){
		SoundRender->bPresent = FALSE;
		return;
	}
#endif
	Sound->_initialize	(window);
}

void CSound_manager_interface::_destroy	()
{
	Sound->_clear		();
    xr_delete			(SoundRender);
    Sound				= 0;
}

