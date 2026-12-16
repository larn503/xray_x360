#include "../../xrCore/xrCore.h"
#include "game_graph.h"
#include "game_graph_reader_xbox.h"

#ifdef _XBOX
bool CGameGraph::validate_native(IReader& reader,LPCSTR& error){
    if(reader.tell()!=0||reader.length()<0){error="reader_position";return false;}
    XrGameGraph::View view;return XrGameGraph::validate(reader.pointer(),u32(reader.length()),view,error);
}

void GameGraph::CHeader::load_native(IReader* reader){
    XrGameGraph::View view;LPCSTR error="reader_bounds";
    const bool valid=reader&&reader->elapsed()>=0&&XrGameGraph::header(reader->pointer(),u32(reader->elapsed()),view,error);
    if(!valid){Debug.fatal(DEBUG_INFO,"Game graph header: %s",error);abort();}
    m_version=view.data[0];m_vertex_count=_GRAPH_ID(view.vertices);m_edge_count=view.edges;m_death_point_count=view.points;
    CopyMemory(&m_guid,view.data+11,16);m_levels.clear();
    for(u32 i=0;i<view.level_count;++i){
        const XrGameGraph::LevelView& input=view.levels[i];SLevel level;
        level.m_name=input.name;level.m_offset=XrGameGraph::vector(input.offset);level.m_id=input.id;level.m_section=input.section;
        CopyMemory(&level.m_guid,input.guid,16);m_levels.insert(mk_pair(level.m_id,level));
    }
    reader->advance(int(view.header_bytes));
}

void CGameGraph::initialize_native(){
    m_reader=NULL;m_nodes=NULL;m_current_level_some_vertex_id=_GRAPH_ID(-1);
    if(!xr_FS||!FS.m_Flags.is(CLocatorAPI::flReady)||!FS.path_exist("$game_data$")){
        Debug.fatal(DEBUG_INFO,"Game graph requires ready Core FS/game_data alias");abort();
    }
    string_path path;FS.update_path(path,"$game_data$",GRAPH_NAME);m_reader=FS.r_open(path);
    XrGameGraph::View view;LPCSTR error="missing_file";
    if(!m_reader||!XrGameGraph::validate(m_reader->pointer(),u32(m_reader->length()),view,error)){
        if(m_reader)FS.r_close(m_reader);Debug.fatal(DEBUG_INFO,"Game graph load: %s",error);abort();
    }
    m_header.load(m_reader);
    const u64 total=u64(view.vertices)*sizeof(CVertex)+u64(view.edges)*sizeof(CEdge)+u64(view.points)*sizeof(CLevelPoint);
    if(total>0x7fffffffu){FS.r_close(m_reader);Debug.fatal(DEBUG_INFO,"Game graph runtime size overflow");abort();}
    u8* memory=xr_alloc<u8>(u32(total));ZeroMemory(memory,u32(total));m_nodes=(CVertex*)memory;
    R_ASSERT2((size_t(memory)%4)==0&&__alignof(CVertex)>=4&&__alignof(CEdge)>=4&&__alignof(CLevelPoint)>=4,"Game graph runtime alignment");
    const u32 native_edges=view.vertices*sizeof(CVertex),native_points=native_edges+view.edges*sizeof(CEdge);
    const u32 disk_edges=view.vertices*42,disk_points=disk_edges+view.edges*6;
    const u8* data=view.data+view.header_bytes;
    for(u32 i=0;i<view.vertices;++i){
        const u8* input=data+i*42;CVertex& node=m_nodes[i];
        node.tLocalPoint=XrGameGraph::vector(input);node.tGlobalPoint=XrGameGraph::vector(input+12);
        node.tLevelID=input[24];node.tNodeID=u32(input[25])|(u32(input[26])<<8)|(u32(input[27])<<16);
        CopyMemory(node.tVertexTypes,input+28,4);node.tNeighbourCount=input[40];node.tDeathPointCount=input[41];
        node.dwEdgeOffset=native_edges+((XrGameGraph::word(input+32)-disk_edges)/6)*sizeof(CEdge);
        node.dwPointOffset=native_points+((XrGameGraph::word(input+36)-disk_points)/20)*sizeof(CLevelPoint);
    }
    CEdge* edges=(CEdge*)(memory+native_edges);
    for(u32 i=0;i<view.edges;++i){const u8* input=data+disk_edges+i*6;edges[i].m_vertex_id=XrGameGraph::half(input);edges[i].m_path_distance=XrGameGraph::real(input+2);}
    CLevelPoint* points=(CLevelPoint*)(memory+native_points);
    for(u32 i=0;i<view.points;++i){const u8* input=data+disk_points+i*20;points[i].tPoint=XrGameGraph::vector(input);points[i].tNodeID=XrGameGraph::word(input+12);points[i].fDistance=XrGameGraph::real(input+16);}
    FS.r_close(m_reader);m_reader=NULL;m_enabled.assign(view.vertices,true);
    Msg("* Game graph ready: vertices=%u edges=%u points=%u runtime_bytes=%u",view.vertices,view.edges,view.points,u32(total));
}
#endif
