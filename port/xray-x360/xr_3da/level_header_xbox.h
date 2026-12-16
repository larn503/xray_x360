#pragma once
#ifdef _XBOX
#include "../xrCore/xr_chunk_header.h"
#include "xrLevel.h"

struct xrLevelHeaderView {
    hdrLEVEL header;
    u32 end;
};

// Validate the complete top-level chunk envelope before exposing the header.
// Opaque payloads belong to their original loaders, not to this header reader.
inline bool xr_decode_level_header_xbox(const void* source,u32 bytes,
    xrLevelHeaderView& result,LPCSTR& error)
{
    error="level_header_null";
    if(!source&&bytes)return false;
    const u8* data=static_cast<const u8*>(source);
    xrLevelHeaderView view;ZeroMemory(&view,sizeof(view));bool found=false;
    for(u32 at=0;at<bytes;) {
        xr_chunk_header chunk;
        if(!xr_decode_chunk_header(data+at,bytes-at,&chunk)) {
            error="level_chunk_extent";return false;
        }
        const u32 id=chunk.raw_id&0x7fffffffu;
        for(u32 prior=0;prior<at;prior+=8+xr_read_le32(data+prior+4)) {
            if((xr_read_le32(data+prior)&0x7fffffffu)==id) {
                error="level_duplicate_chunk";return false;
            }
        }
        if(id==fsL_HEADER) {
            if(chunk.raw_id&0x80000000u) {error="level_header_compressed";return false;}
            if(chunk.size!=4) {error="level_header_size";return false;}
            view.header.XRLC_version=xr_read_le16(data+at+8);
            view.header.XRLC_quality=xr_read_le16(data+at+10);
            if(view.header.XRLC_version!=XRCL_PRODUCTION_VERSION) {error="level_header_version";return false;}
            if(view.header.XRLC_quality>ebqCustom) {error="level_header_quality";return false;}
            view.end=at+12;found=true;
        }
        at+=8+chunk.size;
    }
    if(!found) {error="level_header_missing";return false;}
    result=view;error="ok";return true;
}

// On success retain the legacy cursor immediately after the header payload.
// Failed validation changes neither the caller's header nor its reader cursor.
inline bool xr_read_level_header_xbox(IReader& reader,hdrLEVEL& result,LPCSTR& error)
{
    if(reader.tell()!=0||reader.length()<0) {error="level_reader_position";return false;}
    xrLevelHeaderView view;
    if(!xr_decode_level_header_xbox(reader.pointer(),u32(reader.length()),view,error))return false;
    result=view.header;reader.seek(view.end);return true;
}
#endif
