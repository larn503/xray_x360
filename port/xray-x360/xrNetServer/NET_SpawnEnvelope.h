#ifndef XR_NET_SPAWN_ENVELOPE_H
#define XR_NET_SPAWN_ENVELOPE_H
// Explicit LE preflight for the audited SoC v118 generic spawn envelope.
// Does not parse class-specific STATE/UPDATE payloads or create any entities.
namespace xr_spawn {
    struct envelope {
        char section[64];
        u16 replacement_bytes,respawn,id,parent,phantom,flags,version,script_version,custom_bytes,spawn_id;
        u8 game_id,rp;
        u32 state_offset,state_bytes,trailing_bytes;
    };
    inline u16 le16(const u8* p) { return u16(u16(p[0])|(u16(p[1])<<8)); }
    struct cursor {
        const u8* data;u32 size,at;
        cursor(const void* p,u32 n):data((const u8*)p),size(n),at(0){}
        const u8* take(u32 count) {
            if(at>size||count>size-at)return NULL;
            const u8* p=data+at;at+=count;return p;
        }
        const u8* string(u32 capacity,u32& bytes) {
            if(at>=size)return NULL;
            const u8* p=data+at;const u8* end=(const u8*)memchr(p,0,size-at);
            if(!end||u32(end-p)>=capacity)return NULL;
            bytes=u32(end-p)+1;at+=bytes;return p;
        }
    };
    inline bool invalid(LPCSTR& reason,LPCSTR value) {reason=value;return false;}
    inline bool validate118(const void* data,u32 bytes,envelope& output,LPCSTR& reason) {
        if(!data)return invalid(reason,"null_packet");
        if(bytes<2||bytes>8192)return invalid(reason,"packet_size");
        cursor c(data,bytes);if(le16(c.take(2))!=1)return invalid(reason,"message_type");
        u32 section_bytes=0,replacement_bytes=0;
        const u8* section=c.string(64,section_bytes);
        if(!section||section_bytes==1)return invalid(reason,"section_string");
        if(!c.string(256,replacement_bytes))return invalid(reason,"replacement_string");
        const u8* fixed=c.take(36);if(!fixed)return invalid(reason,"fixed_header");
        // Six IEEE754 fields: reject NaN and infinity without PPC float loads.
        for(u32 i=0;i<6;++i) {
            const u8* f=fixed+2+i*4;
            if((f[3]&0x7f)==0x7f&&(f[2]&0x80))return invalid(reason,"nonfinite_transform");
        }
        const u16 flags=le16(fixed+34);
        if(!(flags&32))return invalid(reason,"version_flag");
        const u8* version=c.take(2);
        if(!version)return invalid(reason,"version_field");
        if(le16(version)!=118)return invalid(reason,"unsupported_version");
        const u8* script=c.take(2);if(!script)return invalid(reason,"script_version_field");
        const u8* custom=c.take(2);if(!custom)return invalid(reason,"custom_size_field");
        const u16 custom_bytes=le16(custom);
        if(!c.take(custom_bytes))return invalid(reason,"custom_data_bounds");
        const u8* spawn_id=c.take(2);if(!spawn_id)return invalid(reason,"spawn_id_field");
        const u32 state_offset=c.at;const u8* state=c.take(2);
        if(!state)return invalid(reason,"state_size_field");
        const u16 state_bytes=le16(state);
        if(state_bytes<2||state_bytes>bytes-state_offset)return invalid(reason,"state_bounds");
        envelope result;ZeroMemory(&result,sizeof(result));CopyMemory(result.section,section,section_bytes);
        result.replacement_bytes=u16(replacement_bytes);result.game_id=fixed[0];result.rp=fixed[1];
        result.respawn=le16(fixed+26);result.id=le16(fixed+28);result.parent=le16(fixed+30);
        result.phantom=le16(fixed+32);result.flags=flags;result.version=118;
        result.script_version=le16(script);result.custom_bytes=custom_bytes;result.spawn_id=le16(spawn_id);
        result.state_offset=state_offset;result.state_bytes=state_bytes;
        result.trailing_bytes=bytes-state_offset-state_bytes;
        output=result;reason=NULL;return true;
    }
}
#endif
