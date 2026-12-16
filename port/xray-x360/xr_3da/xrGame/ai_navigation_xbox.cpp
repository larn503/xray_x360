#include "stdafx.h"
#include "game_graph.h"
#include "level_graph.h"
#include "level_graph_reader_xbox.h"
#include "ai_navigation_xbox.h"

#ifdef _XBOX
namespace XrAiNavigation {
bool validate_streams(const CGameGraph& game,LPCSTR name,IReader& ai,IReader& cross,LPCSTR& error){
    if(!name||!name[0]){error="navigation_level_name";return false;}
    const CGameGraph::SLevel* identity=game.header().level(name,false);
    if(!identity){error="navigation_level_unknown";return false;}
    XrLevelGraph::View view;if(!XrLevelGraph::validate(ai,view,error))return false;
    xrGUID guid;CopyMemory(&guid,view.header+40,16);
    return CGameLevelCrossTable::validate_native(cross,game,identity->id(),view.count,guid,error);
}
bool validate_files(const CGameGraph& game,LPCSTR name,LPCSTR& error){
    if(!xr_FS||!FS.m_Flags.is(CLocatorAPI::flReady)||!FS.path_exist("$level$")){
        error="navigation_FS_or_alias";return false;
    }
    IReader* ai=FS.r_open("$level$","level.ai");if(!ai){error="navigation_AI_missing";return false;}
    IReader* cross=FS.r_open("$level$","level.gct");
    if(!cross){FS.r_close(ai);error="navigation_cross_missing";return false;}
    const bool valid=validate_streams(game,name,*ai,*cross,error);FS.r_close(cross);FS.r_close(ai);return valid;
}
bool validate_loaded(const CGameGraph& game,LPCSTR name,const CLevelGraph& level,const CGameLevelCrossTable& cross,LPCSTR& error){
    if(!name||!name[0]){error="navigation_level_name";return false;}
    const CGameGraph::SLevel* identity=game.header().level(name,false);
    if(!identity){error="navigation_level_unknown";return false;}
    if(!cross.validate_references(game,identity->id(),level.header().vertex_count(),level.header().guid(),error))return false;
    for(u32 id=0;id<game.header().vertex_count();++id){
        const CGameGraph::CVertex* node=game.vertex(id);if(node->level_id()!=identity->id())continue;
        if(!level.valid_vertex_id(node->level_vertex_id())||!level.inside(node->level_vertex_id(),node->level_point())){
            error="navigation_anchor_position";return false;
        }
        CGameGraph::const_spawn_iterator point,end;game.begin_spawn(id,point,end);
        for(;point!=end;++point)if(!level.valid_vertex_id(point->level_vertex_id())||!level.inside(point->level_vertex_id(),point->level_point())){
            error="navigation_death_point_position";return false;
        }
    }
    error="ok";return true;
}
}
#endif
