#pragma once

// Xbox transport policy only. Inputs are live owned C strings, not raw packets.
namespace XrSessionTransport {
typedef char require_params512[(sizeof(Core.Params)==512)?1:-1];
typedef char require_names64[(sizeof(Core.UserName)==64 && sizeof(Core.CompName)==64)?1:-1];
inline bool reject(LPCSTR& reason,LPCSTR value) { reason=value; return false; }
inline bool length(LPCSTR text,u32 capacity,u32& size)
{
    if(!text) return false;
    for(u32 i=0;i<capacity;++i) if(!text[i]) { size=i; return true; }
    return false;
}
inline bool field_fits(LPCSTR text,LPCSTR key,u32 capacity)
{
    LPCSTR start=strstr(text,key);
    if(!start) return true;
    start+=strlen(key); LPCSTR end=strchr(start,'/');
    return (end?u32(end-start):u32(strlen(start)))<capacity;
}
inline bool local_peer(LPCSTR client)
{
    LPCSTR end=strchr(client,'/');const u32 count=end?u32(end-client):u32(strlen(client));
    const char* host="localhost";
    if(count==9) {
        bool equal=true;
        for(u32 i=0;i<9;++i) { char c=client[i]; if(c>='A' && c<='Z') c=char(c+32); equal=equal && c==host[i]; }
        if(equal) return true;
    }
    return count==9 && !memcmp(client,"127.0.0.1",9);
}
inline bool request(LPCSTR server,LPCSTR client,LPCSTR params,LPCSTR fallback,LPCSTR& reason)
{
    u32 server_bytes=0,client_bytes=0,param_bytes=0,name_bytes=0;
    if(!server || !server[0]) return reject(reason,"server_missing");
    if(!length(server,1024,server_bytes)) return reject(reason,"server_extent");
    LPCSTR mode=strchr(server,'/');
    if(!mode) return reject(reason,"mode");
    const u32 level_bytes=u32(mode-server);
    if(!level_bytes || level_bytes>=64) return reject(reason,"level_extent");
    ++mode; LPCSTR mode_end=strchr(mode,'/');const u32 mode_bytes=mode_end?u32(mode_end-mode):u32(strlen(mode));
    if(mode_bytes!=6 || memcmp(mode,"single",6)) return reject(reason,"mode");
    // The persistent service copies its first four slash fields into string256.
    LPCSTR start=server;
    for(u32 i=0;i<4;++i) {
        LPCSTR end=strchr(start,'/');
        if((end?u32(end-start):u32(strlen(start)))>=256) return reject(reason,"server_token");
        if(!end) break;
        start=end+1;
    }
    if(!client || !client[0]) return reject(reason,"client_missing");
    if(!length(client,1024,client_bytes)) return reject(reason,"client_extent");
    if(!local_peer(client)) return reject(reason,"remote_peer");
    if(!length(params,512,param_bytes)) return reject(reason,"params_extent");
    if(strstr(params,"-no_direct_connect")) return reject(reason,"direct_disabled");
    if(!length(fallback,64,name_bytes)) return reject(reason,"fallback_extent");
    LPCSTR name=strstr(client,"/name=");
    if(!name) {
        if(client_bytes+6+name_bytes>=512) return reject(reason,"default_name_extent");
    } else if(!name[6] || name[6]=='/') {
        // Match the original empty-name branch's actual name= prefix/tail.
        LPCSTR prefix=strstr(client,"name=");LPCSTR tail=strchr(prefix,'/');
        if(u32(prefix-client)+5+name_bytes+(tail?u32(strlen(tail)):0)>=1024)
            return reject(reason,"empty_name_extent");
    }
    if(!field_fits(server,"psw=",64)) return reject(reason,"server_password");
    if(!field_fits(client,"/cdkey=",64)) return reject(reason,"client_cdkey");
    reason="ok"; return true;
}
inline bool reject_owned(LPSTR& server,LPSTR& client,LPCSTR params,LPCSTR fallback,LPCSTR& reason)
{
    if(request(server,client,params,fallback,reason)) return false;
    if(server==client) client=NULL;
    xr_free(server); xr_free(client);
    return true;
}
}
