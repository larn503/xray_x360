#include "stdafx.h"
#include "frustum.h"

#pragma warning(disable:4995)
// mmsystem.h
#ifndef _XBOX
#define MMNOSOUND
#define MMNOMIDI
#define MMNOAUX
#define MMNOMIXER
#define MMNOJOY
#include <mmsystem.h>
#endif
// d3dx9.h
#include <d3dx9.h>
#pragma warning(default:4995)

#include "x_ray.h"
#include "render.h"
#ifdef _XBOX
#include "device_run_xbox.h"
#include "session_observe_xbox.h"
#include "xr_input.h"
#include "../xbox360/runtime/session/frame_phases.h"
#include "../xbox360/runtime/session/worker_measurement.inl"
#define XR_PHASE(x) xr_frame_phase::enter(xr_frame_phase::x)
#endif

#ifdef _XBOX
namespace xr_session_observe_xbox {
namespace { volatile LONG counts[event_count]={0,0,0,0}; }
void hit(Event event) { InterlockedIncrement(&counts[event]); }
void reset() { for(u32 i=0;i<event_count;++i)InterlockedExchange(&counts[i],0); }
Snapshot snapshot() {
    Snapshot value;
    for(u32 i=0;i<event_count;++i)value.values[i]=u32(InterlockedCompareExchange(&counts[i],0,0));
    return value;
}
}
#endif

ENGINE_API CRenderDevice Device;
ENGINE_API BOOL g_bRendering = FALSE; 

BOOL		g_bLoaded = FALSE;
ref_light	precache_light = 0;

BOOL CRenderDevice::Begin	()
{
#ifndef DEDICATED_SERVER
	HW.Validate		();
#ifndef _XBOX
	HRESULT	_hr		= HW.pDevice->TestCooperativeLevel();
    if (FAILED(_hr))
	{
		// If the device was lost, do not render until we get it back
		if		(D3DERR_DEVICELOST==_hr)		{
			Sleep	(33);
			return	FALSE;
		}

		// Check if the device is ready to be reset
		if		(D3DERR_DEVICENOTRESET==_hr)
		{
			Reset	();
		}
	}

#else
	R_ASSERT2(b_is_Ready && HW.pDevice && HW.pBaseRT && HW.pBaseZB,
		"Xbox Device::Begin requires actual ready graphics owners");
#endif
	CHK_DX					(HW.pDevice->BeginScene());
	RCache.OnFrameBegin		();
	RCache.set_CullMode		(CULL_CW);
	RCache.set_CullMode		(CULL_CCW);
	if (HW.Caps.SceneMode)	overdrawBegin	();
	FPU::m24r	();
	g_bRendering = 	TRUE;
#endif
	return		TRUE;
}

void CRenderDevice::Clear	()
{
	CHK_DX(HW.pDevice->Clear(0,0,
		D3DCLEAR_ZBUFFER|
		(psDeviceFlags.test(rsClearBB)?D3DCLEAR_TARGET:0)|
		(HW.Caps.bStencil?D3DCLEAR_STENCIL:0),
		D3DCOLOR_XRGB(0,0,0),1,0
		));
}

extern void CheckPrivilegySlowdown();
#include "resourcemanager.h"
#ifdef _XBOX
#include "display_xbox.inl"
#endif

void CRenderDevice::End		(void)
{
#ifdef _XBOX
#ifndef DEDICATED_SERVER

	VERIFY	(HW.pDevice);

	if (HW.Caps.SceneMode)	overdrawEnd		();

	// 
	if (dwPrecacheFrame)
	{
		::Sound->set_master_volume	(0.f);
		dwPrecacheFrame	--;
		pApp->load_draw_internal	();
		if (0==dwPrecacheFrame)
		{
            // XDK bindings do not retain the client-owned texture reference.
            // Retire loading-draw bindings before their last owners are freed.
            RCache.OnFrameEnd();
			Gamma.Update		();

			if(precache_light) precache_light->set_active	(false);
			if(precache_light) precache_light.destroy		();
			::Sound->set_master_volume						(1.f);
			pApp->destroy_loading_shaders					();
			Resources->DestroyNecessaryTextures				();
			Memory.mem_compact								();
			Msg												("* MEMORY USAGE: %d K",Memory.mem_usage()/1024);
			CheckPrivilegySlowdown							();
		}
	}

    xr_display::render();
	g_bRendering		= FALSE;
	// end scene
	RCache.OnFrameEnd	();
	Memory.dbg_check		();
    CHK_DX				(HW.pDevice->EndScene());

	XR_PHASE(Present);
	HRESULT _hr		= HW.pDevice->Present( NULL, NULL, NULL, NULL );
	XR_PHASE(End);
	R_ASSERT2(SUCCEEDED(_hr), "Xbox Device presentation failed");
#endif
#else
#ifndef DEDICATED_SERVER

	VERIFY	(HW.pDevice);

	if (HW.Caps.SceneMode)	overdrawEnd		();

	// 
	if (dwPrecacheFrame)
	{
		::Sound->set_master_volume	(0.f);
		dwPrecacheFrame	--;
		pApp->load_draw_internal	();
		if (0==dwPrecacheFrame)
		{
			Gamma.Update		();

			if(precache_light) precache_light->set_active	(false);
			if(precache_light) precache_light.destroy		();
			::Sound->set_master_volume						(1.f);
			pApp->destroy_loading_shaders					();
			Resources->DestroyNecessaryTextures				();
			Memory.mem_compact								();
			Msg												("* MEMORY USAGE: %d K",Memory.mem_usage()/1024);
			CheckPrivilegySlowdown							();
		}
	}

	g_bRendering		= FALSE;
	// end scene
	RCache.OnFrameEnd	();
	Memory.dbg_check		();
    CHK_DX				(HW.pDevice->EndScene());

	HRESULT _hr		= HW.pDevice->Present( NULL, NULL, NULL, NULL );
	if				(D3DERR_DEVICELOST==_hr)	return;			// we will handle this later
	//R_ASSERT2		(SUCCEEDED(_hr),	"Presentation failed. Driver upgrade needed?");
#endif
#endif
}


volatile u32	mt_Thread_marker		= 0x12345678;
void 			mt_Thread	(void *ptr)	{
	while (true) {
		// waiting for Device permission to execute
		Device.mt_csEnter.Enter	();

		if (Device.mt_bMustExit) {
			Device.mt_bMustExit = FALSE;				// Important!!!
			Device.mt_csEnter.Leave();					// Important!!!
			return;
		}
		// we has granted permission to execute
		mt_Thread_marker			= Device.dwFrame;
 
#ifdef _XBOX
        cordon_worker::run(Device);
#else
		for (u32 pit=0; pit<Device.seqParallel.size(); pit++)
			Device.seqParallel[pit]	();
		Device.seqParallel.clear_not_free	();
		Device.seqFrameMT.Process	(rp_Frame);
#endif

		// now we give control to device - signals that we are ended our work
		Device.mt_csEnter.Leave	();
		// waits for device signal to continue - to start again
		Device.mt_csLeave.Enter	();
		// returns sync signal to device
		Device.mt_csLeave.Leave	();
	}
}

#include "igame_level.h"
void CRenderDevice::PreCache	(u32 amount)
{
	if (HW.Caps.bForceGPU_REF)	amount=0;
#ifdef DEDICATED_SERVER
	amount = 0;
#endif
	// Msg			("* PCACHE: start for %d...",amount);
	dwPrecacheFrame	= dwPrecacheTotal = amount;
	if(amount && !precache_light && g_pGameLevel)
	{
		precache_light					= ::Render->light_create();
		precache_light->set_shadow		(false);
		precache_light->set_position	(vCameraPosition);
		precache_light->set_color		(255,255,255);
		precache_light->set_range		(5.0f);
		precache_light->set_active		(true);
	}
}


int g_svDedicateServerUpdateReate = 100;

ENGINE_API xr_list<LOADING_EVENT>			g_loading_events;

#ifdef _XBOX
namespace {
volatile LONG device_exit_xbox = 0;
volatile LONG device_running_xbox = 0;
void device_activate_xbox(BOOL active)
{
    if (Device.b_is_Active == active) return;
    Device.b_is_Active = active;
    if (active) Device.seqAppActivate.Process(rp_AppActivate);
    else Device.seqAppDeactivate.Process(rp_AppDeactivate);
    Msg("XBOX_DEVICE_ACTIVE value=%d", active);
}
DWORD WINAPI device_worker_xbox(LPVOID context)
{
    if (context) {
        const DWORD target = *static_cast<const DWORD*>(context);
        const DWORD previous = XSetThreadProcessor(GetCurrentThread(),target);
        Msg("XBOX_WORKER_AFFINITY target=%u previous=%u actual=%u",
            target,previous,GetCurrentProcessorNumber());
    }
    _initialize_cpu_thread();
    mt_Thread(NULL);
    return 0;
}
}
void xr_device_request_exit_xbox(const char* reason)
{
    R_ASSERT2(reason && reason[0], "Native Device exit requires a diagnostic reason");
    if (!InterlockedExchange(&device_exit_xbox, 1))
        Msg("XBOX_DEVICE_EXIT_REQUEST reason=%s", reason);
}
#endif
void CRenderDevice::Run			()
{
//	DUMP_PHASE;
	g_bLoaded		= FALSE;
#ifdef _XBOX
    R_ASSERT2(this == &Device, "Xbox Run requires the genuine global Device owner");
    const LONG already_running = InterlockedCompareExchange(&device_running_xbox, 1, 0);
    R_ASSERT2(!already_running,
        "Xbox Device::Run is already active");
    R_ASSERT2(b_is_Ready && HW.pDevice && Resources && Statistic && pApp,
        "Xbox Device::Run requires genuine application and device owners");
    HANDLE notifications = XNotifyCreateListener(XNOTIFY_SYSTEM);
    R_ASSERT2(notifications && notifications != INVALID_HANDLE_VALUE,
        "Xbox Device cannot acquire system notifications");
    bool input_exit_queued = false;
#else
	MSG				msg;
    BOOL			bGotMsg;
#endif
	Log				("Starting engine...");
	thread_name		("X-RAY Primary thread");

	// Startup timers and calculate timer delta
	dwTimeGlobal				= 0;
	Timer_MM_Delta				= 0;
	{
#ifdef _XBOX
        u32 time_mm = GetTickCount();
        while (GetTickCount() == time_mm) Sleep(0);
        u32 time_system = GetTickCount();
#else
		u32 time_mm			= timeGetTime	();
		while (timeGetTime()==time_mm);			// wait for next tick
		u32 time_system		= timeGetTime	();
#endif
		u32 time_local		= TimerAsync	();
		Timer_MM_Delta		= time_system-time_local;
	}

	// Start all threads
//	InitializeCriticalSection	(&mt_csEnter);
//	InitializeCriticalSection	(&mt_csLeave);
	mt_csEnter.Enter			();
	mt_bMustExit				= FALSE;
#ifdef _XBOX
    // The default kernel placement inherits the creator's hardware thread.
    const DWORD mainProcessor = GetCurrentProcessorNumber();
    DWORD workerProcessor = mainProcessor < 2 ? 2 : 0;
    void* placement = cordon_worker::separateCore && mainProcessor < 6 ? &workerProcessor : NULL;
    Msg("XBOX_WORKER_PLACEMENT main=%u requested=%u separate=%u",
        mainProcessor,placement ? workerProcessor : mainProcessor,placement ? 1u : 0u);
    HANDLE worker = CreateThread(NULL, 0, device_worker_xbox, placement, 0, NULL);
    if (!worker) {
        const DWORD error = GetLastError();
        mt_csEnter.Leave();
        CloseHandle(notifications);
        Msg("! XBOX_DEVICE_WORKER_CREATE error=%u", error);
        FATAL("Xbox Device cannot start its actual frame worker");
    }
#else
	thread_spawn				(mt_Thread,"X-RAY Secondary thread",0,0);
#endif

	// Message cycle
#ifndef _XBOX
    PeekMessage					( &msg, NULL, 0U, 0U, PM_NOREMOVE );
#endif

	seqAppStart.Process			(rp_AppStart);

	CHK_DX(HW.pDevice->Clear(0,0,D3DCLEAR_TARGET,D3DCOLOR_XRGB(0,0,0),1,0));

#ifdef _XBOX
    bool guideVisible=false;
    unsigned guidePresents=0;
    const bool guideTest=strstr(Core.Params,"-test_guide_pump")!=NULL;
    bool testRan=false;
    device_activate_xbox(TRUE);
    Log("XBOX_DEVICE_RUN worker_started=1 notifications_owned=1");
    while (!InterlockedCompareExchange(&device_exit_xbox, 0, 0))
    {
        DWORD notification = 0; ULONG_PTR parameter = 0;
        while (XNotifyGetNext(notifications, 0, &notification, &parameter)) {
            if (notification == XN_SYS_UI) guideVisible=(parameter!=0);
        }
        if (guideTest && !testRan && g_pGameLevel && dwFrame>60 && !g_loading_events.size()) {
            guideVisible=true;
            if (guidePresents>=8) {guideVisible=false;testRan=true;}
        }
        device_activate_xbox(guideVisible ? FALSE : TRUE);
        if (guideVisible) {
            // System UI is composed at Present. Keep presenting while the game is inactive.
            if (!guidePresents) Msg("XBOX_GUIDE_BEGIN frame=%u",dwFrame);
            // A flip can discard the previous back buffer. Supply a defined background
            // on each overlay frame; the system draws the Guide during presentation.
            CHK_DX(HW.pDevice->Clear(0,NULL,D3DCLEAR_TARGET,D3DCOLOR_XRGB(0,0,0),1.f,0));
            CHK_DX(HW.pDevice->Present(NULL,NULL,NULL,NULL));
            ++guidePresents;
            Sleep(16);
            continue;
        }
        if (guidePresents) {
            Msg("XBOX_GUIDE_RESUME presents=%u frame=%u",guidePresents,dwFrame);
            guidePresents=0;
        }
        if (!input_exit_queued && pInput && pInput->exit_requested_xbox()) {
            // Preserve actual application disconnect/quit handlers and cleanup.
            Engine.Event.Defer("KERNEL:disconnect");
            Engine.Event.Defer("KERNEL:quit");
            input_exit_queued = true;
            Log("XBOX_DEVICE_INPUT_EXIT events=disconnect,quit");
        }
        {
#else
	while( WM_QUIT != msg.message  )
    {
        bGotMsg = PeekMessage( &msg, NULL, 0U, 0U, PM_REMOVE );
        if( bGotMsg )
        {
              TranslateMessage	( &msg );
              DispatchMessage	( &msg );
         }
        else
        {
#endif
			if (b_is_Ready) {

#ifdef DEDICATED_SERVER
				u32 FrameStartTime = TimerGlobal.GetElapsed_ms();
#endif
				if (psDeviceFlags.test(rsStatistic))	g_bEnableStatGather	= TRUE;
				else									g_bEnableStatGather	= FALSE;
				if(g_loading_events.size())
				{
					if( g_loading_events.front() () )
						g_loading_events.pop_front();
					
					pApp->LoadDraw				();
					continue;
#ifdef _XBOX
				}else {
                    XR_PHASE(Update);
                    FrameMove();
                    XR_PHASE(Dispatch);
                }
#else
				}else
					FrameMove						( );
#endif

				// Precache
				if (dwPrecacheFrame)
				{
					float factor					= float(dwPrecacheFrame)/float(dwPrecacheTotal);
					float angle						= PI_MUL_2 * factor;
					vCameraDirection.set			(_sin(angle),0,_cos(angle));	vCameraDirection.normalize	();
					vCameraTop.set					(0,1,0);
					vCameraRight.crossproduct		(vCameraTop,vCameraDirection);

					mView.build_camera_dir			(vCameraPosition,vCameraDirection,vCameraTop);
				}

				// Matrices
				mFullTransform.mul			( mProject,mView	);
				RCache.set_xform_view		( mView				);
				RCache.set_xform_project	( mProject			);
				D3DXMatrixInverse			( (D3DXMATRIX*)&mInvFullTransform, 0, (D3DXMATRIX*)&mFullTransform);

				// *** Resume threads
				// Capture end point - thread must run only ONE cycle
				// Release start point - allow thread to run
				mt_csLeave.Enter			();
#ifdef _XBOX
                const bool measureWorker = cordon_worker::enabled;
                const u32 mainProcessor = measureWorker ? GetCurrentProcessorNumber() : 0;
                const u64 releaseWorker = measureWorker ? cordon_worker::tick() : 0;
                mt_csEnter.Leave();
                const u64 yielding = measureWorker ? cordon_worker::tick() : 0;
                if (!cordon_worker::skipYield)
                    Sleep(0);
                const u64 resumed = measureWorker ? cordon_worker::tick() : 0;
#else
				mt_csEnter.Leave			();
				Sleep						(0);
#endif

#ifdef _XBOX
#ifndef DEDICATED_SERVER
				Statistic->RenderTOTAL_Real.FrameStart	();
				Statistic->RenderTOTAL_Real.Begin		();
				if (b_is_Active)							{
					XR_PHASE(Begin);
                    if (Begin())				{

						XR_PHASE(Render);
                    seqRender.Process						(rp_Render);
						if (psDeviceFlags.test(rsCameraPos) || psDeviceFlags.test(rsStatistic) || Statistic->errors.size())	
							Statistic->Show						();
						XR_PHASE(End);
                    End										();
                        xr_display::pace();
					}
				}
				Statistic->RenderTOTAL_Real.End			();
				Statistic->RenderTOTAL_Real.FrameEnd	();
				Statistic->RenderTOTAL.accum	= Statistic->RenderTOTAL_Real.accum;
#endif
				XR_PHASE(Join);
                    // *** Suspend threads
#else
#ifndef DEDICATED_SERVER
				Statistic->RenderTOTAL_Real.FrameStart	();
				Statistic->RenderTOTAL_Real.Begin		();
				if (b_is_Active)							{
					if (Begin())				{

						seqRender.Process						(rp_Render);
						if (psDeviceFlags.test(rsCameraPos) || psDeviceFlags.test(rsStatistic) || Statistic->errors.size())	
							Statistic->Show						();
						End										();
					}
				}
				Statistic->RenderTOTAL_Real.End			();
				Statistic->RenderTOTAL_Real.FrameEnd	();
				Statistic->RenderTOTAL.accum	= Statistic->RenderTOTAL_Real.accum;
#endif
				// *** Suspend threads
#endif
				// Capture startup point
				// Release end point - allow thread to wait for startup point
#ifdef _XBOX
                const u64 waiting = measureWorker ? cordon_worker::tick() : 0;
#endif
				mt_csEnter.Enter						();
#ifdef _XBOX
                const u64 joined = measureWorker ? cordon_worker::tick() : 0;
#endif
				mt_csLeave.Leave						();

#ifdef _XBOX
				XR_PHASE(Fallback);
                    // Ensure, that second thread gets chance to execute anyway
                const bool fallback = dwFrame != mt_Thread_marker;
                if (fallback)
                    cordon_worker::run(*this);
                if (measureWorker)
                    cordon_worker::finish(fallback, mainProcessor, releaseWorker, yielding,
                                          resumed, waiting, joined);
                XR_PHASE(Outside);
#else
				// Ensure, that second thread gets chance to execute anyway
				if (dwFrame!=mt_Thread_marker)			{
					for (u32 pit=0; pit<Device.seqParallel.size(); pit++)
						Device.seqParallel[pit]			();
					Device.seqParallel.clear_not_free	();
					seqFrameMT.Process					(rp_Frame);
				}
#endif
#ifdef DEDICATED_SERVER
				u32 FrameEndTime = TimerGlobal.GetElapsed_ms();
				u32 FrameTime = (FrameEndTime - FrameStartTime);
				/*
				string1024 FPS_str = "";
				string64 tmp;
				strcat(FPS_str, "FPS Real - ");
				if (dwTimeDelta != 0)
					strcat(FPS_str, ltoa(1000/dwTimeDelta, tmp, 10));
				else
					strcat(FPS_str, "~~~");

				strcat(FPS_str, ", FPS Proj - ");
				if (FrameTime != 0)
					strcat(FPS_str, ltoa(1000/FrameTime, tmp, 10));
				else
					strcat(FPS_str, "~~~");
				
*/
				u32 DSUpdateDelta = 1000/g_svDedicateServerUpdateReate;
				if (FrameTime < DSUpdateDelta)
				{
					Sleep(DSUpdateDelta - FrameTime);
//					Msg("sleep for %d", DSUpdateDelta - FrameTime);
//					strcat(FPS_str, ", sleeped for ");
//					strcat(FPS_str, ltoa(DSUpdateDelta - FrameTime, tmp, 10));
				}

//				Msg(FPS_str);
#endif

			} else {
				Sleep		(100);
			}
			if (!b_is_Active)	Sleep	(1);
        }
    }
	seqAppEnd.Process		(rp_AppEnd);

	// Stop Balance-Thread
	mt_bMustExit			= TRUE;
	mt_csEnter.Leave		();
#ifdef _XBOX
    const DWORD joined = WaitForSingleObject(worker, 30000);
    if (joined != WAIT_OBJECT_0) {
        Msg("! XBOX_DEVICE_WORKER_JOIN result=%u error=%u", joined, GetLastError());
        FATAL("Xbox Device frame worker did not terminate within 30 seconds");
    }
    R_ASSERT2(!mt_bMustExit, "Xbox Device worker returned without acknowledging stop");
    const BOOL worker_closed = CloseHandle(worker);
    R_ASSERT2(worker_closed, "Xbox Device cannot close joined worker handle");
    device_activate_xbox(FALSE);
    const BOOL notifications_closed = CloseHandle(notifications);
    R_ASSERT2(notifications_closed, "Xbox Device cannot close notification listener");
    InterlockedExchange(&device_exit_xbox, 0);
    InterlockedExchange(&device_running_xbox, 0);
    Log("XBOX_DEVICE_RUN_RETURN worker_joined=1 notifications_closed=1");
#else
	while (mt_bMustExit)	Sleep(0);
#endif
//	DeleteCriticalSection	(&mt_csEnter);
//	DeleteCriticalSection	(&mt_csLeave);
}

void ProcessLoading(RP_FUNC *f);
void CRenderDevice::FrameMove()
{
	dwFrame			++;

	dwTimeContinual	= TimerMM.GetElapsed_ms	();
	if (psDeviceFlags.test(rsConstantFPS))	{
		// 20ms = 50fps
		fTimeDelta		=	0.020f;			
		fTimeGlobal		+=	0.020f;
		dwTimeDelta		=	20;
		dwTimeGlobal	+=	20;
	} else {
		// Timer
		float fPreviousFrameTime = Timer.GetElapsed_sec(); Timer.Start();	// previous frame
		fTimeDelta = 0.1f * fTimeDelta + 0.9f*fPreviousFrameTime;			// smooth random system activity - worst case ~7% error
		if (fTimeDelta>.1f) fTimeDelta=.1f;									// limit to 15fps minimum

		if(Paused())		fTimeDelta = 0.0f;

//		u64	qTime		= TimerGlobal.GetElapsed_clk();
		fTimeGlobal		= TimerGlobal.GetElapsed_sec(); //float(qTime)*CPU::cycles2seconds;
		u32	_old_global	= dwTimeGlobal;
		dwTimeGlobal	= TimerGlobal.GetElapsed_ms	();	//u32((qTime*u64(1000))/CPU::cycles_per_second);
		dwTimeDelta		= dwTimeGlobal-_old_global;
	}

	// Frame move
	Statistic->EngineTOTAL.Begin	();
	if(!g_bLoaded) 
		ProcessLoading				(rp_Frame);
	else
		seqFrame.Process			(rp_Frame);
	Statistic->EngineTOTAL.End	();
}

void ProcessLoading				(RP_FUNC *f)
{
	Device.seqFrame.Process				(rp_Frame);
	g_bLoaded							= TRUE;
}

ENGINE_API BOOL bShowPauseString = TRUE;
#include "IGame_Persistent.h"

void CRenderDevice::Pause(BOOL bOn, BOOL bTimer, BOOL bSound, LPCSTR reason)
{
	static int snd_emitters_ = -1;

	if (g_bBenchmark)	return;


#ifdef DEBUG
	Msg("pause [%s] timer=[%s] sound=[%s] reason=%s",bOn?"ON":"OFF", bTimer?"ON":"OFF", bSound?"ON":"OFF", reason);
#endif // DEBUG

#ifndef DEDICATED_SERVER	

	if(bOn)
	{
		if(!Paused())						
			bShowPauseString				= TRUE;

		if( bTimer && g_pGamePersistent->CanBePaused() )
			g_pauseMngr.Pause				(TRUE);
	
		if(bSound){
			snd_emitters_ =					::Sound->pause_emitters(true);
#ifdef DEBUG
			Log("snd_emitters_[true]",snd_emitters_);
#endif // DEBUG
		}
	}else
	{
		if( bTimer && /*g_pGamePersistent->CanBePaused() &&*/ g_pauseMngr.Paused() )
			g_pauseMngr.Pause				(FALSE);
		
		if(bSound)
		{
			if(snd_emitters_>0) //avoid crash
			{
				snd_emitters_ =				::Sound->pause_emitters(false);
#ifdef DEBUG
				Log("snd_emitters_[false]",snd_emitters_);
#endif // DEBUG
			}else {
#ifdef DEBUG
				Log("Sound->pause_emitters underflow");
#endif // DEBUG
			}
		}
	}

#endif

}

BOOL CRenderDevice::Paused()
{
	return g_pauseMngr.Paused();
};

void CRenderDevice::OnWM_Activate(WPARAM wParam, LPARAM lParam)
{
#ifdef _XBOX
    FATAL("Win32 activation messages are unsupported on Xbox; use native system notifications");
#else
	u16 fActive						= LOWORD(wParam);
	BOOL fMinimized					= (BOOL) HIWORD(wParam);
	BOOL bActive					= ((fActive!=WA_INACTIVE) && (!fMinimized))?TRUE:FALSE;

	if (bActive!=Device.b_is_Active)
	{
		Device.b_is_Active				= bActive;

		if (Device.b_is_Active)	
		{
			Device.seqAppActivate.Process(rp_AppActivate);
#ifndef DEDICATED_SERVER
				ShowCursor			(FALSE);
#endif
		}else	
		{
			Device.seqAppDeactivate.Process(rp_AppDeactivate);
			ShowCursor				(TRUE);
		}
	}
#endif
}