#include "stdafx.h"
#include "level_graph.h"
#include "level_graph_reader_xbox.h"
#include "game_graph_reader_xbox.h"

#ifdef _XBOX
bool CLevelGraph::validate_native(IReader& reader,LPCSTR& error){
    XrLevelGraph::View view;return XrLevelGraph::validate(reader,view,error);
}
void CLevelGraph::initialize_native(LPCSTR file_name){
    m_reader=NULL;m_header=NULL;m_nodes=NULL;
    if(!xr_FS||!FS.m_Flags.is(CLocatorAPI::flReady)){
        Debug.fatal(DEBUG_INFO,"Level graph requires ready Core FS");abort();
    }
    m_reader=FS.r_open(file_name);LPCSTR error="missing_level_graph";XrLevelGraph::View view;
    if(!m_reader||!XrLevelGraph::validate(*m_reader,view,error)){
        if(m_reader)FS.r_close(m_reader);m_reader=NULL;
        Debug.fatal(DEBUG_INFO,"Level graph: %s",error);abort();
    }
    m_header=xr_alloc<CHeader>(1);ZeroMemory(m_header,sizeof(CHeader));
    hdrNODES& header=*m_header;
    header.version=XrGameGraph::word(view.header);header.count=view.count;
    header.size=XrGameGraph::real(view.header+8);header.size_y=XrGameGraph::real(view.header+12);
    header.aabb.min=XrGameGraph::vector(view.header+16);header.aabb.max=XrGameGraph::vector(view.header+28);
    CopyMemory(&header.guid,view.header+40,16);
    m_nodes=xr_alloc<CVertex>(view.count);ZeroMemory(m_nodes,view.count*sizeof(CVertex));
    const u16 flat_plane=pvCompress(Fvector().set(0.f,1.f,0.f));
    u32 vertical_planes=0;
    for(u32 id=0;id<view.count;++id){const u8* bytes=view.nodes+id*21;NodeCompressed& node=m_nodes[id];
        CopyMemory(node.data,bytes,12);const u16 cover=XrGameGraph::half(bytes+12);
        node.cover0=cover&15;node.cover1=(cover>>4)&15;node.cover2=(cover>>8)&15;node.cover3=(cover>>12)&15;
        node.plane=XrGameGraph::half(bytes+14);
        const u32 x=(node.plane&0x1f80)>>7, y=node.plane&127;
        if ((x+y>=127 ? 127-y : y)==0) {
            // The height query intersects a vertical ray. This orientation
            // has no height solution; use the stored cell height everywhere
            // in that cell and preserve its location and links.
            node.plane=flat_plane;
            ++vertical_planes;
        }
        node.p.xz(u32(bytes[16])|(u32(bytes[17])<<8)|(u32(bytes[18])<<16));node.p.y(XrGameGraph::half(bytes+19));
    }
    FS.r_close(m_reader);m_reader=NULL;
    if (vertical_planes)
        Msg("XBOX_LEVEL_GRAPH_VERTICAL_FALLBACK count=%u",vertical_planes);
    Msg("* Level graph ready: nodes=%u rows=%u columns=%u runtime_header=%u runtime_node=%u",view.count,view.rows,view.columns,u32(sizeof(CHeader)),u32(sizeof(CVertex)));
}
#endif
