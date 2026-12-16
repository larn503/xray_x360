#pragma once
#include "static_records_le.h"
#include "../xrRender/sector_root_le.h"
#include "../../xrCore/xr_chunk_header.h"

namespace XrR1LevelRecords {
inline bool finite(const unsigned char* p){return (xr_read_le32(p)&0x7f800000u)!=0x7f800000u;}
inline void scalar(float& output,const unsigned char* p){unsigned bits=xr_read_le32(p);memcpy(&output,&bits,4);}
template<class Color>inline void color(Color& c,const unsigned char* p)
{scalar(c.r,p);scalar(c.g,p+4);scalar(c.b,p+8);scalar(c.a,p+12);}
template<class Vector>inline void vector(Vector& v,const unsigned char* p)
{scalar(v.x,p);scalar(v.y,p+4);scalar(v.z,p+8);}
inline bool light_valid(const void* raw,unsigned bytes)
{
    const unsigned char* p=static_cast<const unsigned char*>(raw);if(!p||bytes!=108)return false;
    const unsigned type=xr_read_le32(p+4);if(type!=1&&type!=2&&type!=3)return false;
    if(type==3){for(unsigned k=15;k<18;++k)if(!finite(p+8+4*k))return false;}
    else {for(unsigned k=0;k<4;++k)if(!finite(p+8+4*k))return false;
        for(unsigned k=12;k<15;++k)if(!finite(p+8+4*k))return false;if(!finite(p+80))return false;}
    return true;
}
template<class Light>inline bool light(const void* raw,unsigned bytes,Light& output,unsigned& controller)
{
    if(!light_valid(raw,bytes))return false;const unsigned char* p=static_cast<const unsigned char*>(raw);
    // Per-field integer-bit copies preserve unused NaNs without FP arithmetic.
    output.type=xr_read_le32(p+4);color(output.diffuse,p+8);color(output.specular,p+24);color(output.ambient,p+40);
    vector(output.position,p+56);vector(output.direction,p+68);scalar(output.range,p+80);scalar(output.falloff,p+84);
    scalar(output.attenuation0,p+88);scalar(output.attenuation1,p+92);scalar(output.attenuation2,p+96);
    scalar(output.theta,p+100);scalar(output.phi,p+104);controller=xr_read_le32(p);return true;
}
inline bool lights(const void* raw,unsigned bytes,unsigned& count,unsigned& suns)
{
    const unsigned char* p=static_cast<const unsigned char*>(raw);if(!p||!bytes||bytes%108)return false;
    unsigned n=bytes/108,directional=0;for(unsigned i=0;i<n;++i){if(!light_valid(p+108*i,108))return false;if(xr_read_le32(p+108*i+4)==3)++directional;}
    if(!directional)return false;count=n;suns=directional;return true;
}
inline bool glows(const void* raw,unsigned bytes,unsigned shaders,unsigned& count)
{
    const unsigned char* p=static_cast<const unsigned char*>(raw);if(!p||!bytes||bytes%18)return false;
    for(unsigned i=0;i<bytes/18;++i){xr_r1_glow_fields g;if(!xr_r1_decode_glow_le(p+18*i,18,shaders,&g))return false;}
    count=bytes/18;return true;
}
inline bool table(const void* raw,unsigned bytes,bool consecutive,unsigned& count)
{
    const unsigned char* p=static_cast<const unsigned char*>(raw);if(!p&&bytes)return false;unsigned at=0,n=0;
    while(at<bytes){xr_chunk_header h;if(!xr_decode_chunk_header(p+at,bytes-at,&h))return false;
        if(consecutive&&((h.raw_id&0x80000000u)||h.raw_id!=n))return false;at+=8+h.size;++n;}
    count=n;return true;
}
inline bool unique_field(const void* raw,unsigned bytes,unsigned id)
{
    const unsigned char* p=static_cast<const unsigned char*>(raw);unsigned at=0,hits=0;
    while(at<bytes){xr_chunk_header h;if(!xr_decode_chunk_header(p+at,bytes-at,&h))return false;
        if((h.raw_id&0x7fffffffu)==id){if(h.raw_id&0x80000000u)return false;++hits;}at+=8+h.size;}
    return hits==1;
}
struct SectorCounts {unsigned portals,sectors,references;};
template<class Reader>inline bool sectors(Reader& level,unsigned visuals,bool need_root,SectorCounts& output)
{
    const unsigned saved=level.tell();level.rewind();unsigned top_count=0;
    const void* top=level.pointer();const unsigned bytes=level.length();
    bool valid=table(top,bytes,false,top_count)&&unique_field(top,bytes,4)&&unique_field(top,bytes,8);
    level.seek(saved);if(!valid)return false;
    Reader* p=xr_r1_open_chunk_allow_empty(level,4);Reader* s=level.open_chunk(8);
    unsigned pc=0,sc=0,refs=0;
    valid=p&&s&&p->length()%80==0;
    if(valid){pc=p->length()/80;valid=table(s->pointer(),s->length(),true,sc)&&sc>0;}
    xr_vector<unsigned> used;if(valid)used.resize(pc,0);
    const unsigned char* portals=p?static_cast<const unsigned char*>(p->pointer()):NULL;
    if(valid)for(unsigned i=0;i<pc;++i){xr_r1_portal_fields field;if(!xr_r1_decode_portal_le(portals+80*i,80,sc,&field)){valid=false;break;}}
    if(valid)for(unsigned i=0;i<sc;++i){Reader* item=s->open_chunk(i);Reader* links=NULL;unsigned root=0,parts=0;
        valid=item&&table(item->pointer(),item->length(),false,parts)&&unique_field(item->pointer(),item->length(),1)&&
            (!need_root||unique_field(item->pointer(),item->length(),2))&&xr_r1_sector_root_le(*item,pc,visuals,need_root,&root);
        if(valid){links=xr_r1_open_chunk_allow_empty(*item,1);valid=links!=NULL;}
        if(valid){const unsigned char* ids=static_cast<const unsigned char*>(links->pointer());
            for(unsigned j=0;j<unsigned(links->length())/2;++j){unsigned id=xr_read_le16(ids+2*j);xr_r1_portal_fields field;
                if(id>=pc||!xr_r1_decode_portal_le(portals+80*id,80,sc,&field)||(field.front!=i&&field.back!=i)){valid=false;break;}
                for(unsigned k=0;k<j;++k)if(id==xr_read_le16(ids+2*k))valid=false;
                if(!valid)break;++used[id];++refs;}}
        if(links)links->close();if(item)item->close();if(!valid)break;}
    if(valid)for(unsigned i=0;i<pc;++i)if(used[i]!=2){valid=false;break;}
    if(p)p->close();if(s)s->close();level.seek(saved);
    if(valid){SectorCounts next={pc,sc,refs};output=next;}return valid;
}
}
