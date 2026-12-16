#include "../../xrCore/xrCore.h"
#include "../../xr_3da/xrGame/game_graph.h"
#include "session_game_graph_values.h"

int main(){
    FILE* file=fopen("session_game_graph_reference.txt","wb");if(!file)return 20;bool good=true;
    fprintf(file,"LAYOUT vertex=%u edge=%u point=%u header=%u vertex_align=%u edge_align=%u point_align=%u header_align=%u vector_align=%u\n",u32(sizeof(GameGraph::CVertex)),u32(sizeof(GameGraph::CEdge)),u32(sizeof(GameGraph::CLevelPoint)),u32(sizeof(GameGraph::CHeader)),u32(__alignof(GameGraph::CVertex)),u32(__alignof(GameGraph::CEdge)),u32(__alignof(GameGraph::CLevelPoint)),u32(__alignof(GameGraph::CHeader)),u32(__alignof(Fvector)));
    u64 known=u64(14695981039346656037ui64);graph_word(known,0x01234567u,4);const bool known_ok=known==u64(0x7c83e9728cd29eddui64);good=good&&known_ok;fprintf(file,"HASH_KNOWN valid=%u actual=%016I64x\n",known_ok?1:0,known);
    for(u32 cycle=0;cycle<2;++cycle){
        Core._initialize("session_game_graph_reference",NULL,TRUE,"graph_fs.ltx");
        CGameGraph* graph=xr_new<CGameGraph>();const GameGraphFingerprint v=graph_fingerprint(*graph);
        const GameGraph::SLevel* selected=graph->header().level("l12u_control_monolith",true);
        if(selected)graph->set_current_level(selected->id());
        const bool valid=v.valid&&selected&&graph->vertex(graph->current_level_vertex())->level_id()==selected->id();good=good&&valid;
        fprintf(file,"GRAPH cycle=%u version=%u levels=%u vertices=%u edges=%u points=%u header_hash=%016I64x content_hash=%016I64x accessors_valid=%u selected_level=%u\n",cycle,graph->header().version(),graph->header().level_count(),v.vertices,v.edges,v.points,v.header,v.content,valid?1:0,selected?selected->id():255);
        xr_delete(graph);Core._destroy();const bool clear=!xr_FS&&!xr_EFS&&!LogFile&&!g_pStringContainer&&!g_pSharedMemoryContainer;good=good&&clear;fprintf(file,"CLEANUP cycle=%u clear=%u\n",cycle,clear?1:0);
    }
    fprintf(file,"GRAPH_REFERENCE %s cycles=2\n",good?"PASS":"FAIL");fclose(file);return good?0:7;
}
