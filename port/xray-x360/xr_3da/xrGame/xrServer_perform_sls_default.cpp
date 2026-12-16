#include "stdafx.h"
#include "xrserver.h"
#include "xrmessages.h"
#ifdef _XBOX
#include "Level.h"
#include "session_walk_anchor_xbox.h"
#include "session_preview_cycle_xbox.h"
namespace {
bool xr_session_option_xbox(const char* option)
{
    unsigned length=0;while(length<sizeof(Core.Params)&&Core.Params[length])++length;
    R_ASSERT2(length<sizeof(Core.Params),"Native session parameters are unterminated");
    const unsigned wanted=unsigned(strlen(option));unsigned at=0;
    while(at<length){
        while(at<length&&(Core.Params[at]==' '||Core.Params[at]=='\t'||Core.Params[at]=='\r'||Core.Params[at]=='\n'))++at;
        const unsigned begin=at;
        while(at<length&&Core.Params[at]!=' '&&Core.Params[at]!='\t'&&Core.Params[at]!='\r'&&Core.Params[at]!='\n')++at;
        if(at-begin==wanted&&!memcmp(Core.Params+begin,option,wanted))return true;
    }
    return false;
}
}
#endif

#if 1//def DEBUG
#	define USE_DESIGNER_KEY
#endif

#ifdef USE_DESIGNER_KEY
#	include "xrServer_Objects_ALife_Monsters.h"
#endif

void xrServer::SLS_Default	()
{
#ifdef _XBOX
    const bool native_anchor=xr_session_option_xbox("-session_monolith_anchor");
    const bool preview_cycle=xr_session_option_xbox("-session_preview_cycle");
    const xr_session_preview_cycle::Anchor* cycle_anchor=NULL;
    unsigned native_records=0,native_excluded=0,native_selected=0;
    if(preview_cycle){
        R_ASSERT2(!native_anchor&&game->Type()==GAME_SINGLE&&!game->custom_sls_default()&&
            xr_session_option_xbox("-level_preview"),"Native cycle requires single preview without ALife");
        cycle_anchor=xr_session_preview_cycle::find(*game->level_name(Level().m_caServerOptions));
        R_ASSERT2(cycle_anchor,"Native cycle has no validated preview map entry");
    }
    if(native_anchor){
        R_ASSERT2(game->Type()==GAME_SINGLE&&!game->custom_sls_default()&&xr_session_option_xbox("-level_preview"),"Native actor anchor requires single preview without ALife");
        const shared_str anchor_level=game->level_name(Level().m_caServerOptions);
        R_ASSERT2(*anchor_level&&!xr_strcmp(*anchor_level,"l12u_control_monolith"),"Native actor anchor map mismatch");
    }
#endif
	if (game->custom_sls_default()) {
		game->sls_default	();
		return;
	}
	// Static level preview: keep a player, but do not run the map's NPC simulation.
	const bool preview = game->Type() == GAME_SINGLE && !!strstr(Core.Params,"-level_preview");

#ifdef USE_DESIGNER_KEY
	bool					_designer = preview || !!strstr(Core.Params,"-designer");
	CSE_ALifeCreatureActor	*_actor = 0;
#endif

	string_path				fn_spawn;
	if (FS.exist(fn_spawn, "$level$", "level.spawn")) {
		IReader*			SP		= FS.r_open(fn_spawn);
		NET_Packet			P;
		u32					S_id;
		for (IReader *S = SP->open_chunk_iterator(S_id); S; S = SP->open_chunk_iterator(S_id,S)) {
#ifdef _XBOX
            ++native_records;
#endif
#ifdef _XBOX
            if(!P.try_construct(S->pointer(),S->length()))FATAL("Xbox level.spawn packet size");
#else
			P.B.count		= S->length();
			S->r			(P.B.data,P.B.count);
#endif
			
			u16				ID;
			P.r_begin		(ID);
			R_ASSERT		(M_SPAWN==ID);
			if (preview) {
				const u32 position = P.r_tell();
				string64 section;
#ifdef _XBOX
                if(!P.try_stringZ(section,sizeof(section)))FATAL("Xbox level.spawn section bounds");
#else
				P.r_stringZ(section);
#endif
				P.r_seek(position);
#ifdef _XBOX
                if(xr_strcmp(section,"actor"))++native_excluded;
#endif
				if (xr_strcmp(section,"actor"))
					continue;
			}
			ClientID clientID;clientID.set(0);

#ifdef USE_DESIGNER_KEY
			CSE_Abstract			*entity = 
#endif
				Process_spawn(P,clientID);
#ifdef USE_DESIGNER_KEY
			if (_designer) {
				CSE_ALifeCreatureActor	*actor = smart_cast<CSE_ALifeCreatureActor*>(entity);
#ifdef _XBOX
                if(actor)++native_selected;
#endif
				if (actor)
					_actor				= actor;
			}
#endif
		}
		FS.r_close			(SP);
	}

#ifdef USE_DESIGNER_KEY
	if (!_designer)
		return;

#ifdef _XBOX
    if(_actor)R_ASSERT2(!native_anchor,"Native actor anchor cannot override an original actor record");
    if(cycle_anchor){
        R_ASSERT2(native_selected==(cycle_anchor->original_actor?1u:0u),"Original preview actor count differs from the map catalog");
        if(_actor)
            Msg("XBOX_SLS_SOURCE records=%u excluded=%u selected=%u fallback=0",native_records,native_excluded,native_selected);
    }
#endif
	if (_actor)
		return;

	_actor					= smart_cast<CSE_ALifeCreatureActor*>(entity_Create("actor"));
	_actor->o_Position		= Fvector().set(0.f,0.f,0.f);
#ifdef _XBOX
    Msg("XBOX_SLS_SOURCE records=%u excluded=%u selected=%u fallback=1",native_records,native_excluded,native_selected);
    if(cycle_anchor){
        _actor->o_Position.set(cycle_anchor->x,cycle_anchor->y,cycle_anchor->z);
        _actor->m_tNodeID=cycle_anchor->level_node;
        Msg("XBOX_SLS_CYCLE_ANCHOR level=%s node=%u position=%.9g,%.9g,%.9g",cycle_anchor->level,
            cycle_anchor->level_node,_actor->o_Position.x,_actor->o_Position.y,_actor->o_Position.z);
    }else if(native_anchor){
        if(xr_session_option_xbox("-session_monolith_walk_anchor")){
            _actor->o_Position.set(xr_session_walk_anchor::x,xr_session_walk_anchor::y,xr_session_walk_anchor::z);
            _actor->m_tNodeID=xr_session_walk_anchor::level_node;
        }else{
            _actor->o_Position.set(17.83057975769043f,-43.269239044189455f,32.769691467285156f);
            _actor->m_tNodeID=2937;
        }
        Msg("XBOX_SLS_ACTOR_ANCHOR node=%u position=%.9g,%.9g,%.9g",_actor->m_tNodeID,_actor->o_Position.x,_actor->o_Position.y,_actor->o_Position.z);
    }
#endif
	_actor->set_name_replace("designer");
	_actor->s_flags.flags	|= M_SPAWN_OBJECT_ASPLAYER;
	NET_Packet				packet;
	packet.w_begin			(M_SPAWN);
	_actor->Spawn_Write		(packet,TRUE);
#ifdef _XBOX
    // This temporary is not registered: Process_spawn decodes a new entity.
    CSE_Abstract* temporary_actor=_actor;
    F_entity_Destroy(temporary_actor);
    _actor=0;
    Msg("XBOX_SLS_TEMPORARY_ACTOR_RELEASE count=1 packet_bytes=%u",packet.B.count);
#endif

	u16						id;
	packet.r_begin			(id);
	R_ASSERT				(id == M_SPAWN);
	ClientID				clientID;
	clientID.set			(0);
	Process_spawn			(packet,clientID);
#endif
}
