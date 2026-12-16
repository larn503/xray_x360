#include "../../xrCore/xrCore.h"
#include "game_graph_reader_xbox.h"
#include "level_graph_reader_xbox.h"

#ifdef _XBOX
namespace XrLevelGraph {
namespace {
bool finite(const u8* p){return (XrGameGraph::word(p)&0x7f800000u)!=0x7f800000u;}
u32 position(const u8* p){return u32(p[0])|(u32(p[1])<<8)|(u32(p[2])<<16);}
u32 link(const u8* node,u32 index){
    const u32 bit=index*23,byte=bit/8,shift=bit%8;
    return (XrGameGraph::word(node+byte)>>shift)&0x7fffffu;
}
}
bool validate(const void* source,u32 bytes,View& result,LPCSTR& error){
    error="ai_header_bounds";if(!source||bytes<56)return false;
    const u8* data=(const u8*)source;View view;view.header=data;view.nodes=data+56;
    if(XrGameGraph::word(data)!=8){error="ai_version";return false;}
    view.count=XrGameGraph::word(data+4);
    if(!view.count||view.count>=0x7fffffu||u64(56)+u64(view.count)*21!=bytes){error="ai_node_count_or_size";return false;}
    for(u32 offset=8;offset<40;offset+=4)if(!finite(data+offset)){error="ai_nonfinite_header";return false;}
    const float cell=XrGameGraph::real(data+8),factor=XrGameGraph::real(data+12);
    if(cell<=0||factor<=0){error="ai_quantization";return false;}
    const Fvector minimum=XrGameGraph::vector(data+16),maximum=XrGameGraph::vector(data+28);
    if(minimum.x>maximum.x||minimum.y>maximum.y||minimum.z>maximum.z){error="ai_box_order";return false;}
    // Check in double before the original float/iFloor arithmetic can overflow.
    const double rows=(double(maximum.z)-minimum.z)/cell+EPS_L+1.5;
    const double columns=(double(maximum.x)-minimum.x)/cell+EPS_L+1.5;
    const double height=(double(maximum.y)-minimum.y)/factor*65535.;
    if(!(rows>=1&&rows<0x7fffff&&columns>=1&&columns<0x7fffff&&height<2147480000.)){
        error="ai_dimensions";return false;
    }
    const float runtime_rows=(maximum.z-minimum.z)/cell+EPS_L+1.5f;
    const float runtime_columns=(maximum.x-minimum.x)/cell+EPS_L+1.5f;
    if(!_valid(runtime_rows)||!_valid(runtime_columns)||runtime_rows>=0x7fffff||runtime_columns>=0x7fffff){error="ai_dimensions";return false;}
    view.rows=u32(iFloor(runtime_rows));view.columns=u32(iFloor(runtime_columns));
    if(!view.rows||!view.columns||u64(view.rows)*view.columns>=0x7fffffu){error="ai_dimensions";return false;}
    u32 previous=0;
    for(u32 id=0;id<view.count;++id){
        const u8* node=view.nodes+id*21;
        for(u32 k=0;k<4;++k){const u32 target=link(node,k);if(target>=view.count&&target!=0x7fffffu){error="ai_link_id";return false;}}
        const u32 xz=position(node+16);
        if(xz>=0x7fffffu||xz/view.rows>=view.columns){error="ai_position_range";return false;}
        if(id&&xz<previous){error="ai_position_order";return false;}previous=xz;
    }
    result=view;error="ok";return true;
}
bool validate(IReader& reader,View& result,LPCSTR& error){
    if(reader.tell()!=0||reader.length()<0){error="reader_position";return false;}
    if(reader.length()<56){error="ai_header_bounds";return false;}
    return validate(reader.pointer(),u32(reader.length()),result,error);
}
}
#endif
