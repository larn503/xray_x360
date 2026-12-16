#include "../../xrCore/xrCore.h"
#include "game_graph.h"
#include "game_graph_reader_xbox.h"

#ifdef _XBOX
namespace {
struct CrossView {const u8* header;const u8* cells;u32 nodes,local_game;};
bool cross_view(IReader& reader,CrossView& view,LPCSTR& error){
    error="reader_position";if(reader.tell()!=0||reader.length()<0)return false;
    if(reader.length()<8){error="chunk_header_bounds";return false;}
    const u8* data=(const u8*)reader.pointer();const u32 size=u32(reader.length());u32 pos=0,header_size=0,cell_size=0;view.header=NULL;view.cells=NULL;
    while(pos<size){
        if(size-pos<8){error="chunk_header_bounds";return false;}
        const u32 tag=XrGameGraph::word(data+pos),length=XrGameGraph::word(data+pos+4);pos+=8;
        if(length>size-pos){error="chunk_payload_bounds";return false;}
        if(tag==0&&!view.header){view.header=data+pos;header_size=length;}
        else if(tag==1&&!view.cells){view.cells=data+pos;cell_size=length;}
        else {error="duplicate_or_unsupported_chunk";return false;}pos+=length;
    }
    if(!view.header||!view.cells||header_size!=44){error="required_chunks";return false;}
    if(XrGameGraph::word(view.header)!=8){error="cross_version";return false;}
    view.nodes=XrGameGraph::word(view.header+4);view.local_game=XrGameGraph::word(view.header+8);
    if(!view.nodes||!view.local_game||view.local_game>65535||u64(view.nodes)*6!=cell_size){error="cross_counts";return false;}
    for(u32 i=0;i<view.nodes;++i){const u32 bits=XrGameGraph::word(view.cells+i*6+2);
        if((bits&0x7f800000u)==0x7f800000u||((bits&0x80000000u)&&(bits&0x7fffffffu))){error="cross_distance";return false;}
    }
    error="ok";return true;
}
}
bool CGameLevelCrossTable::validate_native(IReader& reader,LPCSTR& error){CrossView view;return cross_view(reader,view,error);}

CGameLevelCrossTable::CGameLevelCrossTable(IReader& reader){
    m_tpCrossTableVFS=NULL;m_chunk=NULL;m_tpaCrossTable=NULL;materialize_native(reader);
}
bool CGameLevelCrossTable::validate_native(IReader& reader,const CGameGraph& game,GameGraph::_LEVEL_ID level_id,u32 nodes,const xrGUID& guid,LPCSTR& error){
    if(!validate_native(reader,error))return false;
    CGameLevelCrossTable candidate(reader);return candidate.validate_references(game,level_id,nodes,guid,error);
}
void CGameLevelCrossTable::materialize_native(IReader& reader){
    CrossView view;LPCSTR error="invalid_cross_reader";
    if(!cross_view(reader,view,error)){Debug.fatal(DEBUG_INFO,"Cross table: %s",error);abort();}
    m_tCrossTableHeader.dwVersion=XrGameGraph::word(view.header);m_tCrossTableHeader.dwNodeCount=view.nodes;m_tCrossTableHeader.dwGraphPointCount=view.local_game;
    CopyMemory(&m_tCrossTableHeader.m_level_guid,view.header+12,16);CopyMemory(&m_tCrossTableHeader.m_game_guid,view.header+28,16);
    m_tpaCrossTable=xr_alloc<CCell>(view.nodes);
    for(u32 i=0;i<view.nodes;++i){m_tpaCrossTable[i].tGraphIndex=XrGameGraph::half(view.cells+i*6);m_tpaCrossTable[i].fDistance=XrGameGraph::real(view.cells+i*6+2);}
}
void CGameLevelCrossTable::initialize_native(){
    m_tpCrossTableVFS=NULL;m_chunk=NULL;m_tpaCrossTable=NULL;
    if(!xr_FS||!FS.m_Flags.is(CLocatorAPI::flReady)||!FS.path_exist("$level$")){Debug.fatal(DEBUG_INFO,"Cross table requires ready Core FS/level alias");abort();}
    string_path path;FS.update_path(path,"$level$",CROSS_TABLE_NAME);m_tpCrossTableVFS=FS.r_open(path);LPCSTR error="missing_cross_file";
    if(!m_tpCrossTableVFS||!validate_native(*m_tpCrossTableVFS,error)){if(m_tpCrossTableVFS)FS.r_close(m_tpCrossTableVFS);Debug.fatal(DEBUG_INFO,"Cross table: %s",error);abort();}
    materialize_native(*m_tpCrossTableVFS);FS.r_close(m_tpCrossTableVFS);m_tpCrossTableVFS=NULL;
    Msg("* Cross table ready: nodes=%u local_game=%u runtime_bytes=%u",header().level_vertex_count(),header().game_vertex_count(),header().level_vertex_count()*u32(sizeof(CCell)));
}

bool CGameLevelCrossTable::validate_references(const CGameGraph& game,GameGraph::_LEVEL_ID level_id,u32 level_nodes,const xrGUID& level_guid,LPCSTR& error)const{
    if(header().level_vertex_count()!=level_nodes||header().level_guid()!=level_guid||header().game_guid()!=game.header().guid()){error="cross_count_or_guid";return false;}
    GameGraph::LEVEL_MAP::const_iterator level=game.header().levels().find(level_id);
    if(level==game.header().levels().end()||level->second.guid()!=level_guid){error="cross_level_identity";return false;}
    for(u32 i=0;i<level_nodes;++i){const u32 target=vertex(i).game_vertex_id();if(!game.valid_vertex_id(target)||game.vertex(target)->level_id()!=level_id){error="cross_game_vertex";return false;}}
    u32 local_game=0;
    for(u32 id=0;id<game.header().vertex_count();++id){const CGameGraph::CVertex* node=game.vertex(id);if(node->level_id()!=level_id)continue;++local_game;
        if(node->level_vertex_id()>=level_nodes||vertex(node->level_vertex_id()).game_vertex_id()!=id){error="cross_game_anchor";return false;}
        CGameGraph::const_spawn_iterator point,end;game.begin_spawn(id,point,end);
        for(;point!=end;++point)if(point->level_vertex_id()>=level_nodes||vertex(point->level_vertex_id()).game_vertex_id()!=id){error="cross_death_point";return false;}
    }
    if(local_game!=header().game_vertex_count()){error="cross_local_game_count";return false;}
    error="ok";return true;
}
#endif
