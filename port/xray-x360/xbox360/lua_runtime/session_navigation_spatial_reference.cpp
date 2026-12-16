#include "../../xr_3da/xrGame/stdafx.h"
#include "../../xr_3da/xrGame/game_graph.h"
#include "../../xr_3da/xrGame/level_graph.h"
#ifdef DEBUG
#error Genuine Debug constructor requires real graphics; this Windows reference is Release only
#endif
int main(){
    FILE* output=fopen("session_navigation_spatial_reference.txt","wb");if(!output)return 20;bool good=true;
    for(u32 cycle=0;cycle<2;++cycle){
        Core._initialize("session_navigation_spatial_reference",NULL,TRUE,"navigation_fs.ltx");
        CGameGraph* game=xr_new<CGameGraph>();CLevelGraph* level=xr_new<CLevelGraph>();CGameLevelCrossTable* cross=xr_new<CGameLevelCrossTable>();
        const u32 selected=game->header().level("l12u_control_monolith").id();u32 anchors=0,points=0;bool valid=true;
        for(u32 id=0;id<game->header().vertex_count();++id){const CGameGraph::CVertex* node=game->vertex(id);if(node->level_id()!=selected)continue;
            ++anchors;const u32 local=node->level_vertex_id();valid=valid&&level->valid_vertex_id(local)&&level->inside(local,node->level_point())&&cross->vertex(local).game_vertex_id()==id;
            CGameGraph::const_spawn_iterator point,end;game->begin_spawn(id,point,end);
            for(;point!=end;++point){++points;const u32 local_point=point->level_vertex_id();valid=valid&&level->valid_vertex_id(local_point)&&level->inside(local_point,point->level_point())&&cross->vertex(local_point).game_vertex_id()==id;}
        }
        valid=valid&&anchors==50&&points==382&&selected==17&&level->header().vertex_count()==3982&&cross->header().level_vertex_count()==3982;
        fprintf(output,"NAV_SPATIAL cycle=%u anchors=%u points=%u valid=%u\n",cycle,anchors,points,valid?1:0);good=good&&valid;
        xr_delete(cross);xr_delete(level);xr_delete(game);Core._destroy();const bool clear=!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer;
        good=good&&clear;fprintf(output,"CLEANUP cycle=%u clear=%u\n",cycle,clear?1:0);
    }
    fprintf(output,"NAV_SPATIAL_REFERENCE %s cycles=2\n",good?"PASS":"FAIL");fclose(output);return good?0:7;
}
