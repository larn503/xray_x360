#pragma once
#include "../../xrCore/xr_chunk_header.h"

// Canonical time-child codec only. Other saved-game chunks are separate formats.
namespace XrALifeTimeChunk {
typedef char require_time64[(sizeof(u64)==8)?1:-1];
typedef char require_float32[(sizeof(float)==4)?1:-1];
enum { chunk_id=5, payload_bytes=16, encoded_bytes=24 };
struct Value { u64 time; float factor, normal; };

inline bool finite_bits(u32 bits) { return (bits & 0x7F800000u)!=0x7F800000u; }
inline u32 bits(float value) { u32 result; memcpy(&result,&value,4); return result; }
inline void put32(u8* data,u32 value)
{
    for(unsigned i=0;i<4;++i) data[i]=u8(value>>(i*8));
}
inline bool reject(IReader& reader,int position,LPCSTR& reason,LPCSTR error)
{
    reader.seek(position); reason=error; return false;
}
inline bool read(IReader& reader,Value& output,LPCSTR& reason)
{
    const int position=reader.tell(),length=reader.length();
    if(length<0 || position<0 || position>length) { reason="time_extent"; return false; }
    if(length && !reader.pointer()) { reason="time_null"; return false; }
    unsigned raw=0xFFFFFFFFu;
    const unsigned size=xr_find_chunk_le(reader,chunk_id,&raw);
    if(raw==0xFFFFFFFFu) return reject(reader,position,reason,"time_chunk");
    if(raw & 0x80000000u) return reject(reader,position,reason,"time_compressed");
    if(size!=payload_bytes) return reject(reader,position,reason,"time_size");
    u8 data[payload_bytes]; reader.r(data,payload_bytes);
    const u32 factor=xr_read_le32(data+8),normal=xr_read_le32(data+12);
    if(!finite_bits(factor)) return reject(reader,position,reason,"time_factor_nonfinite");
    if(!finite_bits(normal)) return reject(reader,position,reason,"time_normal_nonfinite");
    Value next;
    next.time=u64(xr_read_le32(data)) | (u64(xr_read_le32(data+4))<<32);
    memcpy(&next.factor,&factor,4); memcpy(&next.normal,&normal,4);
    output=next; reason="ok"; return true;
}
inline bool write(IWriter& writer,const Value& value,LPCSTR& reason)
{
    const u32 factor=bits(value.factor),normal=bits(value.normal);
    if(!finite_bits(factor)) { reason="time_factor_nonfinite"; return false; }
    if(!finite_bits(normal)) { reason="time_normal_nonfinite"; return false; }
    u8 data[encoded_bytes]; put32(data,chunk_id); put32(data+4,payload_bytes);
    put32(data+8,u32(value.time)); put32(data+12,u32(value.time>>32));
    put32(data+16,factor); put32(data+20,normal);
    writer.w(data,encoded_bytes); reason="ok"; return true;
}
}
