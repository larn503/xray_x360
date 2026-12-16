#include "stdafx.h"
#include "../../xrCore/xr_le_reader.h"
#include "patrol_reader_xbox.h"
#include "levelgamedef.h"
#ifdef _XBOX
namespace XrPatrol {
u16 half(const u8* data){return xr_read_le16(data);}
u32 word(const u8* data){return xr_read_le32(data);}
float real(const u8* data){const u32 bits=word(data);float value;CopyMemory(&value,&bits,4);return value;}
namespace {
struct Span {const u8* data;u32 bytes;Span():data(NULL),bytes(0){} Span(const u8* p,u32 n):data(p),bytes(n){}};
bool finite(const u8* value){return (word(value)&0x7f800000u)!=0x7f800000u;}
bool chunks(Span source,LPCSTR& error){
    u32 at=0;
    while(at<source.bytes){
        if(source.bytes-at<8){error="patrol_chunk_header";return false;}
        const u32 tag=word(source.data+at),size=word(source.data+at+4);
        if(tag&0x80000000u){error="patrol_compressed_chunk";return false;}
        if(size>source.bytes-at-8){error="patrol_chunk_extent";return false;}
        for(u32 prior=0;prior<at;prior+=8+word(source.data+prior+4))
            if(word(source.data+prior)==tag){error="patrol_duplicate_chunk";return false;}
        at+=8+size;
    }
    return true;
}
bool find(Span source,u32 wanted,Span& result){
    for(u32 at=0;at<source.bytes;at+=8+word(source.data+at+4))
        if(word(source.data+at)==wanted){result=Span(source.data+at+8,word(source.data+at+4));return true;}
    return false;
}
bool terminated(Span source,bool nonempty){
    if(!source.bytes||(nonempty&&source.bytes==1))return false;
    return memchr(source.data,0,source.bytes)==source.data+source.bytes-1;
}
bool point(Span source,u32& consumed,LPCSTR& error){
    if(source.bytes<17){error="patrol_point_extent";return false;}
    if(!finite(source.data)||!finite(source.data+4)||!finite(source.data+8)){error="patrol_point_nonfinite";return false;}
    const u8* zero=(const u8*)memchr(source.data+16,0,source.bytes-16);
    if(!zero){error="patrol_point_name";return false;}
    consumed=u32(zero-source.data)+1;return true;
}
}
bool validate_path(const void* source,u32 bytes,PathView& result,LPCSTR& error){
    error="patrol_path_null";if(!source)return false;
    const Span data((const u8*)source,bytes);if(!chunks(data,error))return false;
    Span version,name,points,links,type;
    if(!find(data,WAYOBJECT_CHUNK_VERSION,version)||!find(data,WAYOBJECT_CHUNK_NAME,name)||
       !find(data,WAYOBJECT_CHUNK_POINTS,points)||!find(data,WAYOBJECT_CHUNK_LINKS,links)) {error="patrol_required_chunk";return false;}
    if(version.bytes!=2||half(version.data)!=WAYOBJECT_VERSION){error="patrol_version";return false;}
    if(!terminated(name,true)){error="patrol_path_name";return false;}
    if(find(data,WAYOBJECT_CHUNK_TYPE,type)&&(type.bytes!=4||word(type.data)!=wtPatrolPath)){error="patrol_type";return false;}
    if(points.bytes<2||!half(points.data)||half(points.data)>(points.bytes-2)/17){error="patrol_point_count";return false;}
    const u32 count=half(points.data);u32 at=2;
    for(u32 i=0;i<count;++i){u32 size;if(!point(Span(points.data+at,points.bytes-at),size,error))return false;at+=size;}
    if(at!=points.bytes){error="patrol_point_trailer";return false;}
    if(links.bytes<2||u64(half(links.data))*8+2!=links.bytes){error="patrol_link_extent";return false;}
    const u32 edge_count=half(links.data);
    for(u32 i=0;i<edge_count;++i){
        const u8* edge=links.data+2+8*i;
        if(half(edge)>=count||half(edge+2)>=count){error="patrol_link_index";return false;}
        if(!finite(edge+4)||real(edge+4)<0){error="patrol_link_weight";return false;}
        for(u32 j=0;j<i;++j){const u8* prior=links.data+2+8*j;
            if(half(prior)==half(edge)&&half(prior+2)==half(edge+2)){error="patrol_duplicate_edge";return false;}}
    }
    PathView view;view.name=name.data;view.name_bytes=name.bytes;view.points=points.data;view.point_bytes=points.bytes;
    view.links=links.data;view.link_bytes=links.bytes;view.point_count=count;view.edge_count=edge_count;
    result=view;error="ok";return true;
}
bool validate(const void* source,u32 bytes,Counts& result,LPCSTR& error){
    error="patrol_document_null";if(!source&&bytes)return false;
    const Span document((const u8*)source,bytes);if(!chunks(document,error))return false;
    Counts counts={0,0,0};Span paths;
    if(find(document,WAY_PATROLPATH_CHUNK,paths)){
        if(!chunks(paths,error))return false;
        for(u32 at=0;at<paths.bytes;at+=8+word(paths.data+at+4)){
            PathView current;if(!validate_path(paths.data+at+8,word(paths.data+at+4),current,error))return false;
            for(u32 prior=0;prior<at;prior+=8+word(paths.data+prior+4)){
                // Every preceding path was already fully validated.
                Span prior_name;find(Span(paths.data+prior+8,word(paths.data+prior+4)),WAYOBJECT_CHUNK_NAME,prior_name);
                if(prior_name.bytes==current.name_bytes&&!memcmp(prior_name.data,current.name,current.name_bytes)){
                    error="patrol_duplicate_name";return false;
                }
            }
            if(counts.points>u32(-1)-current.point_count||counts.edges>u32(-1)-current.edge_count){error="patrol_total_overflow";return false;}
            ++counts.paths;counts.points+=current.point_count;counts.edges+=current.edge_count;
        }
    }
    result=counts;error="ok";return true;
}
bool validate(IReader& reader,Counts& result,LPCSTR& error){
    if(reader.tell()!=0||reader.length()<0){error="patrol_reader_position";return false;}
    return validate(reader.pointer(),u32(reader.length()),result,error);
}
bool read_point(IReader& reader,Fvector& position,u32& flags,shared_str& name,LPCSTR& error){
    if(reader.tell()<0||reader.tell()>reader.length()){error="patrol_reader_position";return false;}
    const Span data((const u8*)reader.pointer(),u32(reader.elapsed()));u32 size=0;
    if(!point(data,size,error))return false;
    Fvector decoded;decoded.set(real(data.data),real(data.data+4),real(data.data+8));
    name=(LPCSTR)(data.data+16);position=decoded;flags=word(data.data+12);reader.advance(size);error="ok";return true;
}
}
#endif
