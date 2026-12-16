#include "../../xrCore/xrCore.h"
#include "../../xr_3da/xrGame/game_graph.h"
#include "session_game_graph_values.h"

int main(){
    u64 known=u64(14695981039346656037ui64);graph_word(known,0x01234567u,4);
    const bool valid=known==u64(0x7c83e9728cd29eddui64);
    char text[512];sprintf_s(text,sizeof(text),"GRAPH_LAYOUT %s vertex=%u edge=%u point=%u header=%u vertex_align=%u edge_align=%u point_align=%u header_align=%u vector_align=%u known_hash=%016I64x runtime_graph_loaded=0\n",valid?"PASS":"FAIL",u32(sizeof(GameGraph::CVertex)),u32(sizeof(GameGraph::CEdge)),u32(sizeof(GameGraph::CLevelPoint)),u32(sizeof(GameGraph::CHeader)),u32(__alignof(GameGraph::CVertex)),u32(__alignof(GameGraph::CEdge)),u32(__alignof(GameGraph::CLevelPoint)),u32(__alignof(GameGraph::CHeader)),u32(__alignof(Fvector)),known);
    OutputDebugStringA(text);HANDLE file=CreateFileA("game:\\session_game_graph_layout.txt",GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return 20;DWORD written=0;const DWORD length=DWORD(strlen(text));const bool saved=WriteFile(file,text,length,&written,NULL)&&written==length;CloseHandle(file);if(!saved)return 21;return valid?0:7;
}
