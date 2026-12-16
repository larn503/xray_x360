#include "stdafx.h"

#include "ResourceManager.h"
#include "render.h"
#include "IGame_Persistent.h"

#ifdef _XBOX
extern ref_light precache_light;
namespace {
template<class T> void release_callback_storage_xbox(CRegistrator<T>& callbacks)
{
    xr_vector<_REG_INFO> empty;callbacks.R.swap(empty);
}
void release_device_callbacks_xbox(CRenderDevice& device)
{
    // Caller has stopped frame execution. These lists contain nonowning
    // pointers, exactly as in the original clear operation; release capacity
    // before Core rather than leaving it for the process-static destructor.
    release_callback_storage_xbox(device.seqRender);
    release_callback_storage_xbox(device.seqAppActivate);
    release_callback_storage_xbox(device.seqAppDeactivate);
    release_callback_storage_xbox(device.seqAppStart);
    release_callback_storage_xbox(device.seqAppEnd);
    release_callback_storage_xbox(device.seqFrame);
    release_callback_storage_xbox(device.seqFrameMT);
    release_callback_storage_xbox(device.seqDeviceReset);
    xr_vector<fastdelegate::FastDelegate0<> > empty;device.seqParallel.swap(empty);
}
}
#endif

void CRenderDevice::_Destroy	(BOOL bKeepTextures)
{
	DU.OnDeviceDestroy	();
	m_WireShader.destroy		();
	m_SelectionShader.destroy	();

	// before destroy
	b_is_Ready					= FALSE;
	Statistic->OnDeviceDestroy	();
	::Render->destroy			();
	Resources->OnDeviceDestroy	(bKeepTextures);
	RCache.OnDeviceDestroy		();

	Memory.mem_compact			();
}

void CRenderDevice::Destroy	(void) {
#ifdef _XBOX
	if(!b_is_Ready){
        R_ASSERT2(!HW.pDevice && !Resources && !Statistic,
            "Native uncreated Device retains graphics owners");
        R_ASSERT2(seqRender.R.empty() && seqAppActivate.R.empty() && seqAppDeactivate.R.empty() &&
            seqAppStart.R.empty() && seqAppEnd.R.empty() && seqFrame.R.empty() && seqFrameMT.R.empty() &&
            seqDeviceReset.R.empty() && seqParallel.empty(),
            "Native uncreated Device retains live callbacks");
        release_device_callbacks_xbox(*this);
        return;
    }
#else
	if (!b_is_Ready)			return;
#endif

	Log("Destroying Direct3D...");

#ifndef _XBOX
	ShowCursor	(TRUE);
#endif
	HW.Validate					();
#ifdef _XBOX
	// Xenos allocations must stay alive until all submitted draws finish.
	R_ASSERT2(HW.pDevice, "Xbox Device teardown requires its actual graphics owner");
	HW.pDevice->BlockUntilIdle();
#endif

#ifdef _XBOX
    // A real quit can interrupt PreCache before End releases this owner.
    Msg("XBOX_PRECACHE_RELEASE retained=%u frames=%u total=%u",precache_light?1u:0u,dwPrecacheFrame,dwPrecacheTotal);
    if(precache_light){precache_light->set_active(false);precache_light.destroy();}
    dwPrecacheFrame=dwPrecacheTotal=0;
#endif
	_Destroy					(FALSE);

	xr_delete					(Resources);

	// real destroy
	HW.DestroyDevice			();

#ifdef _XBOX
    release_device_callbacks_xbox(*this);
#else
	seqRender.R.clear			();
	seqAppActivate.R.clear		();
	seqAppDeactivate.R.clear	();
	seqAppStart.R.clear			();
	seqAppEnd.R.clear			();
	seqFrame. R.clear			();
	seqFrameMT.R.clear			();
	seqDeviceReset.R.clear		();
	seqParallel.clear			();
#endif

	xr_delete					(Statistic);
}

#include "IGame_Level.h"
#include "CustomHUD.h"
extern BOOL bNeed_re_create_env;
void CRenderDevice::Reset		(bool precache)
{
#ifdef DEBUG
	_SHOW_REF("*ref -CRenderDevice::ResetTotal: DeviceREF:",HW.pDevice);
#endif // DEBUG
	bool b_16_before	= (float)dwWidth/(float)dwHeight > (1024.0f/768.0f+0.01f);

#ifndef _XBOX
	ShowCursor				(TRUE);
#endif
	u32 tm_start			= TimerAsync();
	if (g_pGamePersistent){

//.		g_pGamePersistent->Environment().OnDeviceDestroy();
	}

#ifdef _XBOX
	R_ASSERT2(HW.pDevice, "Xbox Device reset requires its actual graphics owner");
	HW.pDevice->BlockUntilIdle();
#endif
	Resources->reset_begin	();
	Memory.mem_compact		();
	HW.Reset				(m_hWnd);
	dwWidth					= HW.DevPP.BackBufferWidth;
	dwHeight				= HW.DevPP.BackBufferHeight;
	fWidth_2				= float(dwWidth/2);
	fHeight_2				= float(dwHeight/2);
	Resources->reset_end	();

	if (g_pGamePersistent)
	{
//.		g_pGamePersistent->Environment().OnDeviceCreate();
		bNeed_re_create_env = TRUE;
	}
	_SetupStates			();
	if (precache)
		PreCache			(20);
	u32 tm_end				= TimerAsync();
	Msg						("*** RESET [%d ms]",tm_end-tm_start);

#ifndef DEDICATED_SERVER
#ifndef _XBOX
	ShowCursor	(FALSE);
#endif
#endif
		
	seqDeviceReset.Process(rp_DeviceReset);

	bool b_16_after	= (float)dwWidth/(float)dwHeight > (1024.0f/768.0f+0.01f);
	if(b_16_after!=b_16_before && g_pGameLevel && g_pGameLevel->pHUD) 
		g_pGameLevel->pHUD->OnScreenRatioChanged();

#ifdef DEBUG
	_SHOW_REF("*ref +CRenderDevice::ResetTotal: DeviceREF:",HW.pDevice);
#endif // DEBUG
}
