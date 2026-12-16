#include "stdafx.h"
#include "Level.h"
#include "xrMessages.h"
#include "../x_ray.h"
#ifndef _XBOX
#include "GameSpy/GameSpy_GCD_Client.h"
#endif
#ifdef _XBOX
#include "gamespy_challenge_xbox.h"

void xr_session_gamespy_challenge_unavailable_xbox()
{
    Debug.fatal(DEBUG_INFO,"NETWORK_CAPABILITY_UNAVAILABLE operation=gamespy_cdkey_challenge platform=Xbox");
}
#endif


#include "../igame_persistent.h"
void						CLevel::OnGameSpyChallenge			(NET_Packet* P)
{
#ifdef _XBOX
    // Local-only single-player never requests this desktop online service.
    // Reject before touching untrusted challenge bytes or sending a response.
    xr_session_gamespy_challenge_unavailable_xbox();
#else
	Msg("xrGS::CDKey::Level : Responding on Challenge");

	u8	Reauth = P->r_u8();
	string64 ChallengeStr;
	P->r_stringZ(ChallengeStr);
	
	//--------------------------------------------------------------------
	string128 ResponseStr="";
	CGameSpy_GCD_Client GCD;
	GCD.CreateRespond(ResponseStr, ChallengeStr, Reauth);
	//--------- Send Respond ---------------------------------------------
	NET_Packet newP;

	newP.w_begin	(M_GAMESPY_CDKEY_VALIDATION_CHALLENGE_RESPOND);
	newP.w_stringZ(ResponseStr);
	Send(newP, net_flags(TRUE, TRUE, TRUE, TRUE));

//	g_pGamePersistent->LoadTitle("st_validating_cdkey");
#endif
};

