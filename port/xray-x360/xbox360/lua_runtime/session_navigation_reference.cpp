#include "../../xrCore/xrCore.h"
#include "../../xr_3da/xrGame/game_graph.h"
#include "session_game_graph_values.h"

int main(){
    FILE* output=fopen("session_navigation_reference.txt","wb");if(!output)return 20;bool good=true;
    fprintf(output,"NAV_LAYOUT ai_header=%u node=%u position=%u cross_header=%u cell=%u node_align=%u cell_align=%u\n",u32(sizeof(hdrNODES)),u32(sizeof(NodeCompressed)),u32(sizeof(NodePosition)),u32(sizeof(CGameLevelCrossTable::CHeader)),u32(sizeof(CGameLevelCrossTable::CCell)),u32(__alignof(NodeCompressed)),u32(__alignof(CGameLevelCrossTable::CCell)));
    u64 known=u64(14695981039346656037ui64);graph_word(known,0x01234567u,4);good=good&&known==u64(0x7c83e9728cd29eddui64);fprintf(output,"HASH_KNOWN valid=%u\n",good?1:0);
    for(u32 cycle=0;cycle<2;++cycle){
        Core._initialize("session_navigation_reference",NULL,TRUE,"navigation_fs.ltx");
        CGameGraph* game=xr_new<CGameGraph>();CGameLevelCrossTable* cross=xr_new<CGameLevelCrossTable>();IReader* ai=FS.r_open("$level$","level.ai");
        if(!ai)return 25;hdrNODES header;ai->r(&header,sizeof(header));const NodeCompressed* nodes=(const NodeCompressed*)ai->pointer();
        u64 ah=14695981039346656037ui64,an=ah,ch=ah,cc=ah;
        graph_word(ah,header.version,4);graph_word(ah,header.count,4);graph_float(ah,header.size);graph_float(ah,header.size_y);graph_vector(ah,header.aabb.min);graph_vector(ah,header.aabb.max);graph_guid(ah,header.guid);
        bool valid=header.version==8&&ai->length()==int(sizeof(header)+header.count*sizeof(NodeCompressed));u32 links=0;
        for(u32 i=0;i<header.count;++i){
            const NodeCompressed& node=nodes[i];for(u32 k=0;k<4;++k){const u32 target=node.link(u8(k));graph_word(an,target,4);if(target<header.count)++links;else valid=valid&&target==0x7fffff;}
            graph_byte(an,node.light());for(u32 k=0;k<4;++k)graph_word(an,node.cover(u8(k)),2);graph_word(an,node.plane,2);graph_word(an,node.p.xz(),3);graph_word(an,node.p.y(),2);
        }
        const CGameLevelCrossTable::CHeader& h=cross->header();graph_word(ch,h.version(),4);graph_word(ch,h.level_vertex_count(),4);graph_word(ch,h.game_vertex_count(),4);graph_guid(ch,h.level_guid());graph_guid(ch,h.game_guid());
        const CGameGraph::SLevel& level=game->header().level("l12u_control_monolith");
        valid=valid&&h.version()==8&&h.level_vertex_count()==header.count&&h.level_guid()==header.guid&&h.level_guid()==level.guid()&&h.game_guid()==game->header().guid();
        for(u32 i=0;i<h.level_vertex_count();++i){const CGameLevelCrossTable::CCell& cell=cross->vertex(i);const u32 target=cell.game_vertex_id();valid=valid&&game->valid_vertex_id(target)&&game->vertex(target)->level_id()==level.id();graph_word(cc,target,2);graph_float(cc,cell.distance());}
        u32 game_refs=0,point_refs=0;
        for(u32 id=0;id<game->header().vertex_count();++id){const CGameGraph::CVertex* node=game->vertex(id);if(node->level_id()!=level.id())continue;++game_refs;
            valid=valid&&node->level_vertex_id()<header.count&&cross->vertex(node->level_vertex_id()).game_vertex_id()==id;
            CGameGraph::const_spawn_iterator point,end;game->begin_spawn(id,point,end);for(;point!=end;++point){++point_refs;valid=valid&&point->level_vertex_id()<header.count&&cross->vertex(point->level_vertex_id()).game_vertex_id()==id;}
        }
        valid=valid&&game_refs==h.game_vertex_count();good=good&&valid;
        fprintf(output,"NAV cycle=%u nodes=%u valid_links=%u local_game=%u global_game=%u game_refs=%u point_refs=%u ai_header_hash=%016I64x ai_nodes_hash=%016I64x cross_header_hash=%016I64x cross_cells_hash=%016I64x references_valid=%u\n",cycle,header.count,links,h.game_vertex_count(),game->header().vertex_count(),game_refs,point_refs,ah,an,ch,cc,valid?1:0);
        FS.r_close(ai);xr_delete(cross);xr_delete(game);Core._destroy();const bool clear=!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer;good=good&&clear;fprintf(output,"CLEANUP cycle=%u clear=%u\n",cycle,clear?1:0);
    }
    fprintf(output,"NAV_REFERENCE %s cycles=2\n",good?"PASS":"FAIL");fclose(output);return good?0:7;
}
