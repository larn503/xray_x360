#include "stdafx.h"
#include "../resourcemanager.h"
#include "HUDmanager.h"
#include "PHdynamicdata.h"
#include "Physics.h"
#include "level.h"
#include "../x_ray.h"
#include "../igame_persistent.h"
#include "PhysicsGamePars.h"
#ifdef _XBOX
#include "net_queue.h"
#endif
#include "ai_space.h"

extern	pureFrame*				g_pNetProcessor;

BOOL CLevel::net_Start_client	( LPCSTR options )
{
	return FALSE;
}
#include "string_table.h"
bool	CLevel::net_start_client1				()
{
	pApp->LoadBegin	();
	// name_of_server
	string64					name_of_server = "";
//	strcpy						(name_of_server,*m_caClientOptions);
	if (strchr(*m_caClientOptions, '/'))
		strncpy(name_of_server,*m_caClientOptions, strchr(*m_caClientOptions, '/')-*m_caClientOptions);

	if (strchr(name_of_server,'/'))	*strchr(name_of_server,'/') = 0;

	// Startup client
	string256					temp;
	sprintf_s						(temp,"%s %s",
								CStringTable().translate("st_client_connecting_to").c_str(), name_of_server);

	g_pGamePersistent->LoadTitle				(temp);
	return true;
}

#include "xrServer.h"

bool	CLevel::net_start_client2				()
{
	if(psNET_direct_connect)
	{
		Server->create_direct_client();
	}

	connected_to_server = Connect2Server(*m_caClientOptions);
	
	return true;
}

bool	CLevel::net_start_client3				()
{
	if(connected_to_server){
		LPCSTR					level_name = NULL;
		if(psNET_direct_connect)
		{
			level_name	= ai().get_alife() ? *name() : Server->level_name( Server->GetConnectOptions() ).c_str();
		}else
			level_name	= ai().get_alife() ? *name() : net_SessionName	();

		// Determine internal level-ID
		int						level_id = pApp->Level_ID(level_name);
		if (level_id<0)	{
			Disconnect			();
			pApp->LoadEnd		();
			connected_to_server = FALSE;
			m_name				= level_name;
			m_connect_server_err = xrServer::ErrNoLevel;
			return				false;
		}
		pApp->Level_Set			(level_id);
		m_name					= level_name;
		// Load level
#ifdef _XBOX
        const BOOL loaded = Load(level_id);
        if (psNET_direct_connect && !loaded) {
            // The server already sent its initial state. The client game
            // never initialized, so these messages cannot be dispatched.
            u32 discarded = 0;
            while (net_msg_Retreive()) {
                net_msg_Release();
                ++discarded;
            }
            Msg("SESSION_CLIENT_LEVEL_LOAD_FAILED connected=1 ready=%u discarded=%u", bReady ? 1 : 0, discarded);
            connected_to_server = FALSE;
            net_start_result_total = FALSE;
            m_connect_server_err = xrServer::ErrNoLevel;
            return true;
        }
        R_ASSERT2(loaded, "Loading failed.");
#else
		R_ASSERT2				(Load(level_id),"Loading failed.");
#endif

	}
	return true;
}

bool	CLevel::net_start_client4				()
{
	if(connected_to_server){
		// Begin spawn
		g_pGamePersistent->LoadTitle		("st_client_spawning");

		// Send physics to single or multithreaded mode
		LoadPhysicsGameParams				();
		ph_world							= xr_new<CPHWorld>();
		ph_world->Create					();

		// Send network to single or multithreaded mode
		// *note: release version always has "mt_*" enabled
		Device.seqFrameMT.Remove			(g_pNetProcessor);
		Device.seqFrame.Remove				(g_pNetProcessor);
		if (psDeviceFlags.test(mtNetwork))	Device.seqFrameMT.Add	(g_pNetProcessor,REG_PRIORITY_HIGH	+ 2);
		else								Device.seqFrame.Add		(g_pNetProcessor,REG_PRIORITY_LOW	- 2);

		if(!psNET_direct_connect)
		{
			// Waiting for connection/configuration completition
			CTimer	timer_sync	;	timer_sync.Start	();
			while	(!net_isCompleted_Connect())	Sleep	(5);
			Msg		("* connection sync: %d ms", timer_sync.GetElapsed_ms());
			while	(!net_isCompleted_Sync())	{ ClientReceive(); Sleep(5); }
		}

#ifdef _XBOX
        const u32 config_wait_started = psNET_direct_connect ? GetTickCount() : 0;
#endif
		while(!game_configured)			
		{ 
			ClientReceive(); 
#ifdef _XBOX
            if (psNET_direct_connect && !game_configured) {
                const u32 elapsed = GetTickCount() - config_wait_started;
                if (elapsed >= 10000) {
                    // Nothing on this queue has become a ready client object.
                    const u32 pending = u32(game_events->queue.size());
                    game_events->queue.clear();
                    Msg("SESSION_CLIENT_CONFIG_TIMEOUT ms=%u server=%u client=%u pending=%u remaining=%u",
                        elapsed, Server ? 1 : 0, game ? 1 : 0, pending, u32(game_events->queue.size()));
                    connected_to_server = FALSE;
                    net_start_result_total = FALSE;
                    m_connect_server_err = xrServer::ErrConnect;
                    return true;
                }
            }
#endif
			if(Server)
				Server->Update()	;
			Sleep(5); 
		}
/*
		if(psNET_direct_connect)
		{
			ClientReceive(); 
			if(Server)
					Server->Update()	;
			Sleep(5);
		}else

			while(!game_configured)			
			{ 
				ClientReceive(); 
				if(Server)
					Server->Update()	;
				Sleep(5); 
			}
*/
		}
	return true;
}

bool	CLevel::net_start_client5				()
{
	if(connected_to_server){
		// HUD

		// Textures
		if	(!g_dedicated_server)
		{
			pHUD->Load							();
			g_pGamePersistent->LoadTitle				("st_loading_textures");
			Device.Resources->DeferredLoad		(FALSE);
			Device.Resources->DeferredUpload	();
			LL_CheckTextures					();
		}
	}
	return true;
}

bool	CLevel::net_start_client6				()
{
	if(connected_to_server){
		// Sync
		if(g_hud)
			g_hud->OnConnected				();


		g_pGamePersistent->LoadTitle		("st_client_synchronising");
		Device.PreCache						(30);
		net_start_result_total				= TRUE;
	}else{
		net_start_result_total				= FALSE;
	}

	pApp->LoadEnd							(); 
	return true;
}