#pragma once
#include "../../xrCore/xr_chunk_header.h"
#include "../../xrNetServer/NET_SpawnEnvelope.h"

// Classic SLS container framing. Entity-specific payloads remain the genuine
// CSE/Server serializers and dispatch; this layer never creates game objects.
namespace xr_sls {
enum { max_bytes=16*1024*1024,max_packet=8192,max_entities=65535 };
struct chunk_mark {u32 header,body;};
struct record {
    const u8* spawn;u32 spawn_bytes;
    const u8* update;u32 update_bytes;
    u16 id,parent,phantom,flags;
};
inline bool fail(LPCSTR& reason,LPCSTR value){reason=value;return false;}
inline void put16(u8* p,u16 value){p[0]=u8(value);p[1]=u8(value>>8);}
inline void put32(u8* p,u32 value){for(unsigned i=0;i<4;++i)p[i]=u8(value>>(8*i));}

inline bool open(IWriter& writer,u32 id,chunk_mark& output,LPCSTR& reason)
{
    const u32 at=writer.tell();
    if(id&0x80000000u || at>max_bytes-8)return fail(reason,"chunk_write_bounds");
    u8 bytes[8];put32(bytes,id);put32(bytes+4,0);writer.w(bytes,8);
    if(writer.tell()!=at+8)return fail(reason,"chunk_write_progress");
    chunk_mark pending;pending.header=at;pending.body=at+8;output=pending;reason=NULL;return true;
}
inline bool close(IWriter& writer,const chunk_mark& mark,LPCSTR& reason)
{
    const u32 end=writer.tell();
    if(mark.header>max_bytes-8 || mark.body!=mark.header+8 || end<mark.body || end>max_bytes)
        return fail(reason,"chunk_close_bounds");
    u8 bytes[4];put32(bytes,end-mark.body);writer.seek(mark.header+4);
    if(writer.tell()!=mark.header+4)return fail(reason,"chunk_patch_seek");
    writer.w(bytes,4);if(writer.tell()!=mark.body)return fail(reason,"chunk_patch_progress");
    writer.seek(end);if(writer.tell()!=end)return fail(reason,"chunk_restore_seek");
    reason=NULL;return true;
}

inline bool packets(const u8* spawn,u32 spawn_bytes,const u8* update,u32 update_bytes,
    record& output,LPCSTR& reason)
{
    if(!spawn || !update || spawn_bytes<2 || spawn_bytes>=max_packet || update_bytes<5 || update_bytes>=max_packet)
        return fail(reason,"packet_extent");
    xr_spawn::envelope envelope;
    if(!xr_spawn::validate118(spawn,spawn_bytes,envelope,reason))return false;
    if(envelope.trailing_bytes)return fail(reason,"spawn_tail");
    if(!(envelope.flags&1))return fail(reason,"spawn_not_local");
    if(envelope.flags&16)return fail(reason,"phantom_restore_unavailable");
    if(envelope.id==0xffff || envelope.parent==envelope.id)return fail(reason,"spawn_identity");
    if(xr_read_le16(update)!=0 || update_bytes!=5u+update[4])return fail(reason,"update_frame");
    if(xr_read_le16(update+2)!=envelope.id)return fail(reason,"update_identity");
    record pending;pending.spawn=spawn;pending.spawn_bytes=spawn_bytes;pending.update=update;pending.update_bytes=update_bytes;
    pending.id=envelope.id;pending.parent=envelope.parent;pending.phantom=envelope.phantom;pending.flags=envelope.flags;
    output=pending;reason=NULL;return true;
}

inline bool write_record(IWriter& writer,u32 ordinal,const u8* spawn,u32 spawn_bytes,
    const u8* update,u32 update_bytes,LPCSTR& reason)
{
    record validated;
    if(ordinal>=max_entities)return fail(reason,"state_entity_budget");
    if(!packets(spawn,spawn_bytes,update,update_bytes,validated,reason))return false;
    const u32 bytes=8+2+spawn_bytes+2+update_bytes;
    if(writer.tell()>max_bytes-bytes)return fail(reason,"state_write_budget");
    const u32 start=writer.tell();chunk_mark mark;if(!open(writer,ordinal,mark,reason))return false;
    u8 length[2];put16(length,u16(spawn_bytes));writer.w(length,2);writer.w(spawn,spawn_bytes);
    put16(length,u16(update_bytes));writer.w(length,2);writer.w(update,update_bytes);
    if(writer.tell()!=start+bytes)return fail(reason,"state_write_progress");
    return close(writer,mark,reason);
}

inline bool next(const u8* bytes,u32 size,u32& offset,u32 ordinal,record& output,LPCSTR& reason)
{
    if(!bytes || size>max_bytes || offset>size || ordinal>=max_entities)return fail(reason,"state_read_bounds");
    xr_chunk_header header;
    if(!xr_decode_chunk_header(bytes+offset,size-offset,&header))return fail(reason,"state_chunk_bounds");
    if(header.raw_id!=ordinal)return fail(reason,"state_chunk_order");
    const u32 start=offset+8,end=start+header.size;u32 at=start;
    if(end-at<2)return fail(reason,"spawn_length");
    const u32 spawn_bytes=xr_read_le16(bytes+at);at+=2;
    if(spawn_bytes>end-at)return fail(reason,"spawn_bounds");
    const u8* spawn=bytes+at;at+=spawn_bytes;
    if(end-at<2)return fail(reason,"update_length");
    const u32 update_bytes=xr_read_le16(bytes+at);at+=2;
    if(update_bytes!=end-at)return fail(reason,"update_bounds_or_tail");
    record pending;if(!packets(spawn,spawn_bytes,bytes+at,update_bytes,pending,reason))return false;
    output=pending;offset=end;reason=NULL;return true;
}

inline bool state(const u8* bytes,u32 size,u32& count,LPCSTR& reason)
{
    if((!bytes&&size) || size>max_bytes)return fail(reason,"state_extent");
    // Parent references must already exist for the genuine Process_spawn path.
    // This rejects duplicate IDs, self/cyclic/absent/forward parents before any
    // actual entity callback; no game state or allocation is simulated here.
    u8 seen[8192];memset(seen,0,sizeof(seen));u32 at=0,total=0;
    while(at<size){record item;if(!next(bytes,size,at,total,item,reason))return false;
        const u8 mask=u8(1u<<(item.id&7));if(seen[item.id>>3]&mask)return fail(reason,"duplicate_identity");
        if(item.parent!=0xffff && !(seen[item.parent>>3]&(1u<<(item.parent&7))))return fail(reason,"parent_not_preceding");
        seen[item.id>>3]|=mask;++total;
    }
    count=total;reason=NULL;return true;
}

inline bool read_packet(IReader& source,u8* destination,u32 capacity,u32& count,LPCSTR& reason)
{
    const u32 start=source.tell();
    if(source.elapsed()<2)return fail(reason,"packet_length");
    u8 length[2];source.r(length,2);const u32 size=xr_read_le16(length);
    if(!destination || size<2 || size>=max_packet || size>capacity || source.elapsed()<int(size)){
        source.seek(start);return fail(reason,"packet_read_bounds");}
    source.r(destination,size);count=size;reason=NULL;return true;
}

inline bool file(const u8* bytes,u32 size,u32& entities,LPCSTR& reason)
{
    if(!bytes || size>max_bytes)return fail(reason,"file_extent");
    xr_chunk_header description;
    if(!xr_decode_chunk_header(bytes,size,&description) || description.raw_id!=1 ||
        !description.size || description.size>512)return fail(reason,"description_chunk");
    const u8* text=bytes+8;
    if(text[description.size-1]!=0 || memchr(text,0,description.size-1))return fail(reason,"description_string");
    const u32 at=8+description.size;xr_chunk_header server;
    if(!xr_decode_chunk_header(bytes+at,size-at,&server) || server.raw_id!=2 || server.size!=size-at-8)
        return fail(reason,"server_chunk");
    return state(bytes+at+8,server.size,entities,reason);
}
}
