#include "stdafx.h"
#include "base_monster.h"

#include "../../../ai_object_location.h"
#include "../../../game_graph.h"
#include "../../../../../xrNetServer/net_utils.h"
#include "../../../ai_space.h"
#include "../../../hit.h"
#include "../../../PHDestroyable.h"
#include "../../../CharacterPhysicsSupport.h"
#ifdef _XBOX
#include "../monster_update_xbox.h"
typedef char require_monster_graph_id16[(sizeof(GameGraph::_GRAPH_ID) == 2) ? 1 : -1];
#endif
void CBaseMonster::net_Save			(NET_Packet& P)
{
	inherited::net_Save(P);
	m_pPhysics_support->in_NetSave(P);
}

BOOL CBaseMonster::net_SaveRelevant	()
{
	return (inherited::net_SaveRelevant() || BOOL(PPhysicsShell()!=NULL));
}

#ifdef _XBOX
void CBaseMonster::net_Export(NET_Packet& P)
{
    R_ASSERT(Local());
    R_ASSERT(!NET.empty());
    const net_update& N = NET.back();
    XrMonsterUpdates::State value;
    ZeroMemory(&value, sizeof(value));
    value.health = GetfHealth();
    value.timestamp = N.dwTimeStamp;
    value.position = N.p_pos;
    value.model = N.o_model;
    value.yaw = N.o_torso.yaw;
    value.pitch = N.o_torso.pitch;
    value.roll = N.o_torso.roll;
    value.team = u8(g_Team());
    value.squad = u8(g_Squad());
    value.group = u8(g_Group());
    const GameGraph::_GRAPH_ID vertex = ai_location().game_vertex_id();
    value.graph_first = value.graph_second = u16(vertex);
    if (ai().game_graph().valid_vertex_id(vertex)) {
        value.distance_first = Position().distance_to(ai().game_graph().vertex(vertex)->level_point());
        value.distance_second = Position().distance_to(ai().game_graph().vertex(vertex)->level_point());
    }
    LPCSTR error = NULL;
    const bool valid = XrMonsterUpdates::write(P, value, error);
    R_ASSERT3(valid, "Native monster export", error);
    if (!valid) return;
}
#else
void CBaseMonster::net_Export(NET_Packet& P) 
{
	R_ASSERT				(Local());

	// export last known packet
	R_ASSERT				(!NET.empty());
	net_update& N			= NET.back();
	P.w_float				(GetfHealth());
	P.w_u32					(N.dwTimeStamp);
	P.w_u8					(0);
	P.w_vec3				(N.p_pos);
	P.w_float /*w_angle8*/				(N.o_model);
	P.w_float /*w_angle8*/				(N.o_torso.yaw);
	P.w_float /*w_angle8*/				(N.o_torso.pitch);
	P.w_float /*w_angle8*/				(N.o_torso.roll);
	P.w_u8					(u8(g_Team()));
	P.w_u8					(u8(g_Squad()));
	P.w_u8					(u8(g_Group()));

	GameGraph::_GRAPH_ID		l_game_vertex_id = ai_location().game_vertex_id();
	P.w						(&l_game_vertex_id,			sizeof(l_game_vertex_id));
	P.w						(&l_game_vertex_id,			sizeof(l_game_vertex_id));
//	P.w						(&m_fGoingSpeed,			sizeof(m_fGoingSpeed));
//	P.w						(&m_fGoingSpeed,			sizeof(m_fGoingSpeed));
	float					f1 = 0;
	if (ai().game_graph().valid_vertex_id(l_game_vertex_id)) {
		f1					= Position().distance_to	(ai().game_graph().vertex(l_game_vertex_id)->level_point());
		P.w					(&f1,						sizeof(f1));
		f1					= Position().distance_to	(ai().game_graph().vertex(l_game_vertex_id)->level_point());
		P.w					(&f1,						sizeof(f1));
	}
	else {
		P.w					(&f1,						sizeof(f1));
		P.w					(&f1,						sizeof(f1));
	}

}
#endif

#ifdef _XBOX
void CBaseMonster::net_Import(NET_Packet& P)
{
    R_ASSERT(Remote());
    XrMonsterUpdates::State value;
    LPCSTR error = NULL;
    const bool valid = XrMonsterUpdates::read(P, value, error);
    R_ASSERT3(valid, "Native monster import", error);
    if (!valid) return;
    net_update N;
    N.dwTimeStamp = value.timestamp;
    N.p_pos = value.position;
    N.o_model = value.model;
    N.o_torso.yaw = value.yaw;
    N.o_torso.pitch = value.pitch;
    N.o_torso.roll = value.roll;
    SetfHealth(value.health);
    id_Team = value.team;
    id_Squad = value.squad;
    id_Group = value.group;
    // Legacy graph IDs/distances are consumed transport metadata, never applied to ai_location.
    if (NET.empty() || NET.back().dwTimeStamp < N.dwTimeStamp) {
        NET.push_back(N);
        NET_WasInterpolating = TRUE;
    }
    setVisible(TRUE);
    setEnabled(TRUE);
}
#else
void CBaseMonster::net_Import(NET_Packet& P)
{
	R_ASSERT				(Remote());
	net_update				N;

	u8 flags;

	float health;
	P.r_float			(health);
	SetfHealth			(health);

	P.r_u32					(N.dwTimeStamp);
	P.r_u8					(flags);
	P.r_vec3				(N.p_pos);
	P.r_float /*r_angle8*/				(N.o_model);
	P.r_float /*r_angle8*/				(N.o_torso.yaw);
	P.r_float /*r_angle8*/				(N.o_torso.pitch);
	P.r_float /*r_angle8*/				(N.o_torso.roll	);
	id_Team					= P.r_u8();
	id_Squad				= P.r_u8();
	id_Group				= P.r_u8();

	GameGraph::_GRAPH_ID		l_game_vertex_id = ai_location().game_vertex_id();
	P.r						(&l_game_vertex_id,			sizeof(l_game_vertex_id));
	P.r						(&l_game_vertex_id,			sizeof(l_game_vertex_id));

	if (NET.empty() || (NET.back().dwTimeStamp<N.dwTimeStamp))	{
		NET.push_back			(N);
		NET_WasInterpolating	= TRUE;
	}

//	P.r						(&m_fGoingSpeed,			sizeof(m_fGoingSpeed));
//	P.r						(&m_fGoingSpeed,			sizeof(m_fGoingSpeed));
	float					f1 = 0;
	if (ai().game_graph().valid_vertex_id(l_game_vertex_id)) {
		f1					= Position().distance_to	(ai().game_graph().vertex(l_game_vertex_id)->level_point());
		P.r					(&f1,						sizeof(f1));
		f1					= Position().distance_to	(ai().game_graph().vertex(l_game_vertex_id)->level_point());
		P.r					(&f1,						sizeof(f1));
	}
	else {
		P.r					(&f1,						sizeof(f1));
		P.r					(&f1,						sizeof(f1));
	}


	setVisible				(TRUE);
	setEnabled				(TRUE);
}
#endif
