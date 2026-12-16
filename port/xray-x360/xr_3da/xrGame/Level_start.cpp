#include "stdafx.h"
#include "level.h"
#include "Level_Bullet_Manager.h"
#include "xrserver.h"
#include "game_cl_base.h"
#include "xrmessages.h"
#include "xrGameSpyServer.h"
#include "../x_ray.h"
#include "../device.h"
#include "../IGame_Persistent.h"
#include "../xr_ioconsole.h"
#include "MainMenu.h"
#ifdef _XBOX
#include "../Engine.h"
#include "ai_space.h"
#include "script_engine.h"
#include "doug_lea_memory_allocator.h"
#endif

BOOL CLevel::net_Start	( LPCSTR op_server, LPCSTR op_client )
{
	net_start_result_total				= TRUE;
#ifdef _XBOX // XR_SESSION_TRANSPORT_START
	m_connect_server_err = xrServer::ErrConnect;
#endif // XR_SESSION_TRANSPORT_START

	pApp->LoadBegin				();

	//make Client Name if options doesn't have it
	LPCSTR	NameStart	= strstr(op_client,"/name=");
	if (!NameStart)
	{
		string512 tmp;
		strcpy_s(tmp, op_client);
		strcat_s(tmp, "/name=");
		strcat_s(tmp, xr_strlen(Core.UserName) ? Core.UserName : Core.CompName);
		m_caClientOptions			= tmp;
	} else {
		string1024	ret="";
		LPCSTR		begin	= NameStart + xr_strlen("/name="); 
		sscanf			(begin, "%[^/]",ret);
		if (!xr_strlen(ret))
		{
			string1024 tmpstr;
			strcpy_s(tmpstr, op_client);
			*(strstr(tmpstr, "name=")+5) = 0;
			strcat_s(tmpstr, xr_strlen(Core.UserName) ? Core.UserName : Core.CompName);
			const char* ptmp = strstr(strstr(op_client, "name="), "/");
			if (ptmp)
				strcat_s(tmpstr, ptmp);
			m_caClientOptions = tmpstr;
		}
		else
		{
			m_caClientOptions			= op_client;
		};		
	};
	m_caServerOptions			    = op_server;
	//---------------------------------------------------------------------
	m_bDemoPlayMode = FALSE;
	m_aDemoData.clear();
	m_bDemoStarted	= FALSE;
	if (strstr(Core.Params,"-tdemo ") || strstr(Core.Params,"-tdemof "))
	{
		string1024				f_name;
		if (strstr(Core.Params,"-tdemo "))
		{
			sscanf					(strstr(Core.Params,"-tdemo ")+7,"%[^ ] ",f_name);
			m_bDemoPlayByFrame = FALSE;

			Demo_Load	(f_name);	
		}
		else
		{
			sscanf					(strstr(Core.Params,"-tdemof ")+8,"%[^ ] ",f_name);
			m_bDemoPlayByFrame = TRUE;

			m_lDemoOfs = 0;
			Demo_Load_toFrame(f_name, 100, m_lDemoOfs);
		};		
	}
	else
	{
		if (m_caServerOptions.size() == 0 || !strstr(*m_caServerOptions, "single"))
		{
			Demo_PrepareToStore();
		}
	}
	//---------------------------------------------------------------------------
	g_loading_events.push_back	(LOADING_EVENT(this,&CLevel::net_start1));
	g_loading_events.push_back	(LOADING_EVENT(this,&CLevel::net_start2));
	g_loading_events.push_back	(LOADING_EVENT(this,&CLevel::net_start3));
	g_loading_events.push_back	(LOADING_EVENT(this,&CLevel::net_start4));
	g_loading_events.push_back	(LOADING_EVENT(this,&CLevel::net_start5));
	g_loading_events.push_back	(LOADING_EVENT(this,&CLevel::net_start6));
	
	return net_start_result_total;

}

bool CLevel::net_start1				()
{
	// Start client and server if need it
	if (m_caServerOptions.size())
	{
		g_pGamePersistent->LoadTitle		("st_server_starting");

		typedef IGame_Persistent::params params;
		params							&p = g_pGamePersistent->m_game_params;
		// Connect
#ifdef _XBOX // XR_SESSION_TRANSPORT_START
        if(xr_strcmp(p.m_game_type,"single")) {
            Msg("SESSION_START_REJECT reason=parsed_mode");
            net_start_result_total=FALSE;
            m_connect_server_err=xrServer::ErrConnect;
            return true;
        }

#else // XR_SESSION_TRANSPORT_START
		if (!xr_strcmp(p.m_game_type,"single"))
			Server					= xr_new<xrServer>();		
		else
			Server					= xr_new<xrGameSpyServer>();
#endif // XR_SESSION_TRANSPORT_START
		
//		if (!strstr(*m_caServerOptions,"/alife")) 
		if (xr_strcmp(p.m_alife,"alife"))
		{
			string64			l_name = "";
			const char* SOpts = *m_caServerOptions;
			strncpy(l_name, *m_caServerOptions, strchr(SOpts, '/') - SOpts);
			// Activate level
			if (strchr(l_name,'/'))
				*strchr(l_name,'/')	= 0;

			m_name					= l_name;

			int						id = pApp->Level_ID(l_name);

			if (id<0) {
#ifdef _XBOX // XR_SESSION_TRANSPORT_START
                // Stage6 completes the Level-owned loading reference.
                m_connect_server_err=xrServer::ErrNoLevel;
#else // XR_SESSION_TRANSPORT_START
				pApp->LoadEnd				();
#endif // XR_SESSION_TRANSPORT_START
				Log							("Can't find level: ",l_name);
				net_start_result_total		= FALSE;
				return true;
			}
			pApp->Level_Set			(id);
		}
#ifdef _XBOX // XR_SESSION_TRANSPORT_START
        // Do not allocate a server for an unresolved level.
        Server=xr_new<xrServer>();
#endif // XR_SESSION_TRANSPORT_START
	}
	return true;
}

bool CLevel::net_start2				()
{
	if (net_start_result_total && m_caServerOptions.size())
	{
		if ((m_connect_server_err=Server->Connect(m_caServerOptions))!=xrServer::ErrNoError)
		{
			net_start_result_total = false;
			Msg				("! Failed to start server.");
//			Console->Execute("main_menu on");
			return true;
		}
		Server->SLS_Default		();
		m_name					= Server->level_name(m_caServerOptions);
	}
	return true;
}

bool CLevel::net_start3				()
{
	if(!net_start_result_total) return true;
	//add server port if don't have one in options
	if (!strstr(m_caClientOptions.c_str(), "port=") && Server)
	{
		string64	PortStr;
		sprintf_s(PortStr, "/port=%d", Server->GetPort());

		string4096	tmp;
		strcpy_s(tmp, m_caClientOptions.c_str());
		strcat_s(tmp, PortStr);
		
		m_caClientOptions = tmp;
	}
	//add password string to client, if don't have one
	if(m_caServerOptions.size()){
		if (strstr(m_caServerOptions.c_str(), "psw=") && !strstr(m_caClientOptions.c_str(), "psw="))
		{
			string64	PasswordStr = "";
			const char* PSW = strstr(m_caServerOptions.c_str(), "psw=") + 4;
			if (strchr(PSW, '/')) 
				strncpy(PasswordStr, PSW, strchr(PSW, '/') - PSW);
			else
				strcpy_s(PasswordStr, PSW);

			string4096	tmp;
			sprintf_s(tmp, "%s/psw=%s", m_caClientOptions.c_str(), PasswordStr);
			m_caClientOptions = tmp;
		};
	};
	//setting players GameSpy CDKey if it comes from command line
	if (strstr(m_caClientOptions.c_str(), "/cdkey="))
	{
		string64 CDKey;
		const char* start = strstr(m_caClientOptions.c_str(),"/cdkey=") +xr_strlen("/cdkey=");
		sscanf			(start, "%[^/]",CDKey);
		string128 cmd;
		sprintf_s(cmd, "cdkey %s", _strupr(CDKey));
		Console->Execute			(cmd);
	}
	return true;
}

bool CLevel::net_start4				()
{
	if(!net_start_result_total) return true;

	g_loading_events.pop_front();

	g_loading_events.push_front	(LOADING_EVENT(this,&CLevel::net_start_client6));
	g_loading_events.push_front	(LOADING_EVENT(this,&CLevel::net_start_client5));
	g_loading_events.push_front	(LOADING_EVENT(this,&CLevel::net_start_client4));
	g_loading_events.push_front	(LOADING_EVENT(this,&CLevel::net_start_client3));
	g_loading_events.push_front	(LOADING_EVENT(this,&CLevel::net_start_client2));
	g_loading_events.push_front	(LOADING_EVENT(this,&CLevel::net_start_client1));

	return false;
}

bool CLevel::net_start5				()
{
	if (net_start_result_total)
	{
		NET_Packet		NP;
		NP.w_begin		(M_CLIENTREADY);
		Send			(NP,net_flags(TRUE,TRUE));

		if (OnClient() && Server)
		{
			Server->SLS_Clear();
		};
	};
	return true;
}
#include "hudmanager.h"
BOOL				g_start_total_res		= TRUE;
xrServer::EConnect	g_connect_server_err	= xrServer::ErrConnect;

struct LevelLoadFinalizer
{
bool xr_stdcall net_start_finalizer()
{
	if(g_pGameLevel && !g_start_total_res)
	{
#ifdef _XBOX
        if (psNET_direct_connect && Level().Server && !Level().bReady && g_connect_server_err == xrServer::ErrNoLevel) {
            Msg("SESSION_START_FAILED reason=local_level_load");
            Engine.Event.Defer("KERNEL:disconnect");
            return true;
        }
        // Connected configuration failed after its level and client game exist.
        // The loading callbacks have released their references. Leave object
        // teardown to the ordinary application disconnect on the next frame.
        if (Level().Server && Level().game && !Level().game_configured) {
            Msg("SESSION_START_FAILED reason=local_config_timeout");
            Engine.Event.Defer("KERNEL:disconnect");
            return true;
        }
#endif
		shared_str ln	= Level().name();
		Msg				("! Failed to start client. Check the connection or level existance.");
		DEL_INSTANCE	(g_pGameLevel);
		Console->Execute("main_menu on");

		if (g_connect_server_err==xrServer::ErrBELoad)
		{
			MainMenu()->OnLoadError("BattlEye/BEServer.dll");
		}else
		if(g_connect_server_err==xrServer::ErrConnect && !psNET_direct_connect && !g_dedicated_server) 
		{
#ifdef _XBOX // XR_SESSION_TRANSPORT_START
            Msg("SESSION_START_FAILED reason=local_start");
#else // XR_SESSION_TRANSPORT_START
			MainMenu()->SwitchToMultiplayerMenu();
#endif // XR_SESSION_TRANSPORT_START
		}else
		if(g_connect_server_err==xrServer::ErrNoLevel)
		{
#ifdef _XBOX // XR_SESSION_TRANSPORT_START
            Msg("SESSION_START_FAILED reason=local_start");
#else // XR_SESSION_TRANSPORT_START
			MainMenu()->SwitchToMultiplayerMenu();
#endif // XR_SESSION_TRANSPORT_START
			MainMenu()->OnLoadError(ln.c_str());
		}
	}
	return true;
}
};
LevelLoadFinalizer LF;

bool CLevel::net_start6()
{
	g_start_total_res			= net_start_result_total;
	g_connect_server_err		= m_connect_server_err;
	g_loading_events.pop_front	();
	g_loading_events.push_front	(LOADING_EVENT(&LF, &LevelLoadFinalizer::net_start_finalizer));

	//init bullet manager
#ifdef _XBOX // XR_SESSION_TRANSPORT_START
    if(net_start_result_total) {
	BulletManager().Clear		();
	BulletManager().Load		();
    }
#else // XR_SESSION_TRANSPORT_START
	BulletManager().Clear		();
	BulletManager().Load		();
#endif // XR_SESSION_TRANSPORT_START

	pApp->LoadEnd				();

	if(net_start_result_total)
	{
		if (strstr(Core.Params,"-$")) 
		{
			string256				buf,cmd,param;
			sscanf					(strstr(Core.Params,"-$")+2,"%[^ ] %[^ ] ",cmd,param);
			strconcat				(sizeof(buf),buf,cmd," ",param);
			Console->Execute		(buf);
		}

		if	(!g_dedicated_server)
		{
			if (g_hud)
				HUD().GetUI()->OnConnected();
#ifdef _XBOX
        }
        if (strstr(Core.Params,"-session_alife_new") && ai().get_alife()) {
            // Loading temporarily leaves dead Lua objects and free allocator segments
            // behind. Start live play with a tighter incremental GC threshold.
            lua_State* state=ai().script_engine().lua();
            const int before=lua_gc(state,LUA_GCCOUNT,0);
            ai().script_engine().collect_all_garbage();
            lua_gc(state,LUA_GCSETPAUSE,110);
            const int trimmed=dlmalloc_trim(0);
            Msg("ALIFE_CLIENT_GC before_kib=%d after_kib=%d pause=110 trim=%d",
                before,lua_gc(state,LUA_GCCOUNT,0),trimmed);
        }
    }
#else
		}
	}
#endif

#ifdef _XBOX
    return false;
#else
	return false;
#endif
}


void CLevel::InitializeClientGame	(NET_Packet& P)
{
	string256 game_type_name;
	P.r_stringZ(game_type_name);
	if(game && !xr_strcmp(game_type_name, game->type_name()) )
		return;
	
	xr_delete(game);
	Msg("- Game configuring : Started ");
	CLASS_ID clsid			= game_GameState::getCLASS_ID(game_type_name,false);
	game					= smart_cast<game_cl_GameState*> ( NEW_INSTANCE ( clsid ) );
	game->set_type_name(game_type_name);
	game->Init();
	m_bGameConfigStarted	= TRUE;
}

