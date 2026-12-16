#include "../../xrCore/xrCore.h"
#include "game_graph_reader_xbox.h"

#ifdef _XBOX
namespace XrGameGraph {
namespace {
bool finite(const u8* p){return (word(p)&0x7f800000u)!=0x7f800000u;}
bool distance(const u8* p){const u32 bits=word(p);return finite(p)&&(!(bits&0x80000000u)||!(bits&0x7fffffffu));}
bool floats(const u8* p,u32 count){for(u32 i=0;i<count;++i)if(!finite(p+4*i))return false;return true;}
struct Cursor {
    const u8* p;u32 bytes,pos;LPCSTR error;
    Cursor(const void* data,u32 length):p((const u8*)data),bytes(length),pos(0),error("truncated_header"){}
    bool take(u32 size,const u8*& result){if(size>bytes-pos)return false;result=p+pos;pos+=size;return true;}
    bool string(const char*& result){
        const u32 start=pos;
        while(pos<bytes&&pos-start<256){if(!p[pos++]){if(pos==start+1){error="empty_level_string";return false;}result=(const char*)p+start;return true;}}
        error="level_string_bounds";return false;
    }
};
}
bool header(const void* data,u32 bytes,View& out,LPCSTR& error){
    error="truncated_header";if(!data||bytes<28)return false;
    const u8* p=(const u8*)data;
    if(p[0]!=8){error="version";return false;}
    out.data=p;out.vertices=half(p+1);out.edges=word(p+3);out.points=word(p+7);out.level_count=p[27];
    if(!out.vertices||!out.level_count){error="empty_graph";return false;}
    Cursor c(data,bytes);c.pos=28;
    for(u32 i=0;i<out.level_count;++i){
        LevelView& level=out.levels[i];const u8* field;
        if(!c.string(level.name)){error=c.error;return false;}
        if(!c.take(12,level.offset)||!c.take(1,field)){error="truncated_level";return false;}
        if(!floats(level.offset,3)){error="level_offset_finite";return false;}level.id=*field;
        if(!c.string(level.section)||!c.take(16,level.guid)){error=c.error;return false;}
        for(u32 j=0;j<i;++j){
            if(out.levels[j].id==level.id){error="duplicate_level_id";return false;}
            if(!strcmp(out.levels[j].name,level.name)){error="duplicate_level_name";return false;}
        }
    }
    out.header_bytes=c.pos;error="ok";return true;
}
bool validate(const void* data,u32 bytes,View& out,LPCSTR& error){
    if(!header(data,bytes,out,error))return false;
    const u64 nodes=u64(out.vertices)*42,edge_end=nodes+u64(out.edges)*6,point_end=edge_end+u64(out.points)*20;
    if(point_end+out.header_bytes+u64(out.level_count)*4!=bytes){error="array_or_trailer_size";return false;}
    const u8* base=out.data+out.header_bytes;u32 next_edge=u32(nodes),next_point=u32(edge_end);
    bool ids[256]={false};for(u32 i=0;i<out.level_count;++i)ids[out.levels[i].id]=true;
    for(u32 i=0;i<out.vertices;++i){
        const u8* node=base+i*42;
        if(!floats(node,6)){error="vertex_finite";return false;}
        if(!ids[node[24]]){error="vertex_level_id";return false;}
        const u32 edge=word(node+32),point=word(node+36),ec=node[40],pc=node[41];
        if(edge!=next_edge||u64(edge)+u64(ec)*6>edge_end){error="edge_range";return false;}
        if(point!=next_point||u64(point)+u64(pc)*20>point_end){error="point_range";return false;}
        next_edge+=ec*6;next_point+=pc*20;
    }
    if(next_edge!=edge_end||next_point!=point_end){error="unreferenced_records";return false;}
    for(u32 i=0;i<out.edges;++i){const u8* edge=base+u32(nodes)+i*6;
        if(half(edge)>=out.vertices){error="edge_target";return false;}
        if(!distance(edge+2)){error="edge_distance";return false;}
    }
    for(u32 i=0;i<out.points;++i){const u8* point=base+u32(edge_end)+i*20;
        if(!floats(point,3)||!distance(point+16)){error="point_finite_or_distance";return false;}
    }
    for(u32 i=0;i<out.level_count;++i)if(word(base+u32(point_end)+i*4)!=4){error="unsupported_cross_table_trailer";return false;}
    error="ok";return true;
}
}
#endif
