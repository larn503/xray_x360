#pragma once

struct GameGraphFingerprint {
    u64 header,content;u32 vertices,edges,points;bool valid;
};
static void graph_byte(u64& hash,u32 byte){hash=(hash^u64(byte&0xffu))*u64(1099511628211i64);}
static void graph_word(u64& hash,u32 word,u32 bytes){for(u32 i=0;i<bytes;++i){graph_byte(hash,word);word>>=8;}}
static void graph_string(u64& hash,LPCSTR text){while(*text)graph_byte(hash,u8(*text++));graph_byte(hash,0);}
static void graph_float(u64& hash,float value){u32 bits;CopyMemory(&bits,&value,sizeof(bits));graph_word(hash,bits,4);}
static void graph_vector(u64& hash,const Fvector& value){graph_float(hash,value.x);graph_float(hash,value.y);graph_float(hash,value.z);}
static void graph_guid(u64& hash,const xrGUID& guid){const u8* p=(const u8*)&guid;for(u32 i=0;i<16;++i)graph_byte(hash,p[i]);}
static GameGraphFingerprint graph_fingerprint(CGameGraph& graph) {
    GameGraphFingerprint v={u64(14695981039346656037ui64),u64(14695981039346656037ui64),0,0,0,true};
    const CGameGraph::CHeader& h=graph.header();graph_byte(v.header,h.version());graph_word(v.header,h.vertex_count(),2);graph_word(v.header,h.edge_count(),4);graph_word(v.header,h.death_point_count(),4);graph_guid(v.header,h.guid());graph_byte(v.header,h.level_count());
    for(GameGraph::LEVEL_MAP::const_iterator i=h.levels().begin();i!=h.levels().end();++i){const GameGraph::SLevel& l=i->second;graph_string(v.header,*l.name());graph_vector(v.header,l.offset());graph_byte(v.header,l.id());graph_string(v.header,*l.section());graph_guid(v.header,l.guid());}
    for(u32 id=0;id<h.vertex_count();++id) {
        const CGameGraph::CVertex* node=graph.vertex(id);++v.vertices;
        v.valid=v.valid&&graph.valid_vertex_id(id)&&graph.vertex_id(node)==id&&graph.accessible(id);
        graph.accessible(id,false);v.valid=v.valid&&!graph.accessible(id);graph.accessible(id,true);v.valid=v.valid&&graph.accessible(id);
        graph_vector(v.content,node->level_point());graph_vector(v.content,node->game_point());graph_byte(v.content,node->level_id());graph_word(v.content,node->level_vertex_id(),3);
        for(u32 j=0;j<4;++j)graph_byte(v.content,node->vertex_type()[j]);graph_byte(v.content,node->edge_count());graph_byte(v.content,node->death_point_count());
        CGameGraph::const_iterator edge,end;graph.begin(id,edge,end);
        if(edge!=end)v.valid=v.valid&&graph.distance(GameGraph::_GRAPH_ID(id),graph.value(id,edge))==graph.edge_weight(edge);
        for(;edge!=end;++edge){++v.edges;graph_word(v.content,graph.value(id,edge),2);graph_float(v.content,graph.edge_weight(edge));}
        CGameGraph::const_spawn_iterator point,point_end;graph.begin_spawn(id,point,point_end);
        for(;point!=point_end;++point){++v.points;graph_vector(v.content,point->level_point());graph_word(v.content,point->level_vertex_id(),4);graph_float(v.content,point->distance());}
    }
    v.valid=v.valid&&!graph.valid_vertex_id(h.vertex_count())&&v.vertices==h.vertex_count()&&v.edges==h.edge_count()&&v.points==h.death_point_count();
    for(GameGraph::LEVEL_MAP::const_iterator i=h.levels().begin();i!=h.levels().end();++i){u32 first=0;while(first<h.vertex_count()&&graph.vertex(first)->level_id()!=i->first)++first;v.valid=v.valid&&first<h.vertex_count();if(first<h.vertex_count()){graph.set_current_level(i->first);v.valid=v.valid&&graph.current_level_vertex()==first;}}
    return v;
}
