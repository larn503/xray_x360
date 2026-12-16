#ifndef XR_REGISTRY_PREFERENCES_XBOX_H
#define XR_REGISTRY_PREFERENCES_XBOX_H

// Private title-local settings backing. Shared with host file-I/O tests;
// ordinary Windows registry entrypoints do not use this format or backend.
namespace xr_registry_preferences {
enum { wire_size=148, string_kind=1, dword_kind=2 };
enum status { ok, missing, corrupt, io_error, bad_name, bad_value,
              type_mismatch, conflict, generation_overflow, not_ready, path_error };
inline const char* status_name(status s) {
    switch(s) {
    case ok:return "ok";case missing:return "missing";case corrupt:return "corrupt";
    case io_error:return "io_error";case bad_name:return "bad_name";case bad_value:return "bad_value";
    case type_mismatch:return "type_mismatch";case conflict:return "conflict";
    case generation_overflow:return "generation_overflow";case not_ready:return "not_ready";
    case path_error:return "path_error";
    }return "invalid_status";
}
inline u32 read32(const u8* p) {return u32(p[0])|(u32(p[1])<<8)|(u32(p[2])<<16)|(u32(p[3])<<24);}
inline void write32(u8* p,u32 n) {for(u32 i=0;i<4;++i)p[i]=u8(n>>(i*8));}
inline u32 checksum(const u8* p,u32 count) {u32 n=2166136261u;for(u32 i=0;i<count;++i){n^=p[i];n*=16777619u;}return n;}
inline status normalize(const char* input,char (&out)[64]) {
    if(!input)return bad_name;
    char value[64]={0};u32 i=0;
    for(;i<64&&input[i];++i){const u8 c=u8(input[i]);if(c<32||c>126)return bad_name;value[i]=char(c>='A'&&c<='Z'?c+32:c);}
    if(!i||i==64)return bad_name;
    memcpy(out,value,64);return ok;
}
struct record {
    u32 generation,kind,length;char name[64];u8 data[64];
    record(){memset(this,0,sizeof(*this));}
};
inline bool zero_tail(const u8* bytes,u32 first) {for(u32 i=first;i<64;++i)if(bytes[i])return false;return true;}
inline status validate(const record& r) {
    char name[64];if(!r.generation||normalize(r.name,name)!=ok||memcmp(name,r.name,64))return corrupt;
    if(r.kind==string_kind){
        if(!r.length||r.length>64||r.data[r.length-1]||!zero_tail(r.data,r.length))return corrupt;
        for(u32 i=0;i+1<r.length;++i)if(!r.data[i])return corrupt;
    }else if(r.kind==dword_kind){if(r.length!=4||!zero_tail(r.data,4))return corrupt;}
    else return corrupt;
    return ok;
}
inline status encode(const record& r,u8 (&out)[wire_size]) {
    if(validate(r)!=ok)return corrupt;
    u8 bytes[wire_size]={0};memcpy(bytes,"XRV1",4);write32(bytes+4,r.generation);
    write32(bytes+8,r.kind);write32(bytes+12,r.length);memcpy(bytes+16,r.name,64);memcpy(bytes+80,r.data,64);
    write32(bytes+144,checksum(bytes,144));memcpy(out,bytes,wire_size);return ok;
}
inline status decode(const u8* bytes,u32 size,record& out) {
    if(!bytes||size!=wire_size||memcmp(bytes,"XRV1",4)||read32(bytes+144)!=checksum(bytes,144))return corrupt;
    record r;r.generation=read32(bytes+4);r.kind=read32(bytes+8);r.length=read32(bytes+12);
    memcpy(r.name,bytes+16,64);memcpy(r.data,bytes+80,64);if(validate(r)!=ok)return corrupt;out=r;return ok;
}
inline status make_string(const char* name,const char* value,record& out) {
    record r;status s=normalize(name,r.name);if(s!=ok)return s;if(!value)return bad_value;
    u32 count=0;for(;count<64&&value[count];++count){}if(count==64)return bad_value;
    r.kind=string_kind;r.length=count+1;memcpy(r.data,value,r.length);out=r;return ok;
}
inline status make_dword(const char* name,u32 value,record& out) {
    record r;status s=normalize(name,r.name);if(s!=ok)return s;
    r.kind=dword_kind;r.length=4;write32(r.data,value);out=r;return ok;
}
inline status slot_path(const char* root,const char* name,u32 slot,char (&out)[260]) {
    if(!root||!root[0]||slot>1)return path_error;char key[64];status s=normalize(name,key);if(s!=ok)return s;
    u64 hash=0xcbf29ce484222325ui64;for(u32 i=0;key[i];++i){hash^=u8(key[i]);hash*=0x100000001b3ui64;}
    char file[26]="rv_0000000000000000_0.bin";const char* digits="0123456789abcdef";
    for(u32 i=0;i<16;++i)file[3+i]=digits[u32(hash>>((15-i)*4))&15];file[20]=char('0'+slot);
    const size_t length=strlen(root);const bool slash=root[length-1]=='\\'||root[length-1]=='/';
    if(length+(slash?0:1)+strlen(file)>=sizeof(out))return path_error;
    strcpy(out,root);if(!slash)strcat(out,"\\");strcat(out,file);return ok;
}
inline status read_slot(const char* path,const char* expected,record& out) {
    HANDLE file=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE){const DWORD e=GetLastError();return e==ERROR_FILE_NOT_FOUND||e==ERROR_PATH_NOT_FOUND?missing:io_error;}
    DWORD high=0;SetLastError(ERROR_SUCCESS);const DWORD size=GetFileSize(file,&high);
    const DWORD size_error=size==INVALID_FILE_SIZE?GetLastError():ERROR_SUCCESS;
    u8 bytes[wire_size];DWORD count=0;
    bool read=false;if(!size_error&&!high&&size==wire_size)read=ReadFile(file,bytes,wire_size,&count,NULL)!=FALSE;
    const bool closed=CloseHandle(file)!=FALSE;if(!closed)return io_error;
    if(size_error)return io_error;
    if(high||size!=wire_size)return corrupt;if(!read||count!=wire_size)return io_error;
    record value;status s=decode(bytes,wire_size,value);if(s!=ok)return s;
    if(strcmp(value.name,expected))return conflict;out=value;return ok;
}
struct pair_state {
    record value;int active;bool recovered;
    pair_state():active(-1),recovered(false){}
};
inline status load(const char* root,const char* name,pair_state& out) {
    char key[64];status s=normalize(name,key);if(s!=ok)return s;
    record values[2];status codes[2];
    for(u32 i=0;i<2;++i){char path[260];s=slot_path(root,key,i,path);if(s!=ok)return s;codes[i]=read_slot(path,key,values[i]);}
    if(codes[0]==conflict||codes[1]==conflict)return conflict;
    if(codes[0]==io_error||codes[1]==io_error)return io_error;
    if(codes[0]!=ok&&codes[1]!=ok)return codes[0]==missing&&codes[1]==missing?missing:corrupt;
    int active=codes[0]==ok?0:1;
    if(codes[0]==ok&&codes[1]==ok){
        if(values[0].generation==values[1].generation){
            if(values[0].kind!=values[1].kind||values[0].length!=values[1].length||memcmp(values[0].data,values[1].data,64))return conflict;
        }else active=values[1].generation>values[0].generation?1:0;
    }
    pair_state result;result.value=values[active];result.active=active;
    result.recovered=codes[1-active]==corrupt;out=result;return ok;
}
inline status ensure_root(const char* root) {
    if(!root||!root[0])return path_error;
    DWORD attributes=GetFileAttributesA(root);
    if(attributes!=DWORD(-1))return attributes&FILE_ATTRIBUTE_DIRECTORY?ok:path_error;
    if(!CreateDirectoryA(root,NULL)){attributes=GetFileAttributesA(root);if(attributes==DWORD(-1)||!(attributes&FILE_ATTRIBUTE_DIRECTORY))return path_error;}
    return ok;
}
inline status save(const char* root,record value,bool& recovered) {
    char key[64];status s=normalize(value.name,key);if(s!=ok)return s;
    // Validate caller payload before filesystem creation or writes.
    value.generation=1;if(validate(value)!=ok)return bad_value;
    s=ensure_root(root);if(s!=ok)return s;pair_state current;s=load(root,key,current);
    if(s!=ok&&s!=missing)return s;
    if(s==ok&&current.value.generation==0xffffffffu)return generation_overflow;
    const u32 target=s==missing?0:u32(1-current.active);
    value.generation=s==missing?1:current.value.generation+1;
    char path[260];s=slot_path(root,key,target,path);if(s!=ok)return s;u8 bytes[wire_size];s=encode(value,bytes);if(s!=ok)return s;
    HANDLE file=CreateFileA(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL|FILE_FLAG_WRITE_THROUGH,NULL);
    if(file==INVALID_HANDLE_VALUE)return io_error;
    DWORD count=0;bool written=WriteFile(file,bytes,wire_size,&count,NULL)!=FALSE&&count==wire_size;
    if(written)written=FlushFileBuffers(file)!=FALSE;
    const bool closed=CloseHandle(file)!=FALSE;if(!written||!closed)return io_error;
    record check;s=read_slot(path,key,check);if(s!=ok)return s;
    u8 actual[wire_size];if(encode(check,actual)!=ok||memcmp(actual,bytes,wire_size))return io_error;
    recovered=current.recovered;return ok;
}
inline status get_string(const char* root,const char* name,char* output,bool& recovered) {
    if(!output)return bad_value;pair_state state;status s=load(root,name,state);if(s!=ok)return s;
    if(state.value.kind!=string_kind)return type_mismatch;memcpy(output,state.value.data,64);recovered=state.recovered;return ok;
}
inline status get_dword(const char* root,const char* name,u32& output,bool& recovered) {
    pair_state state;status s=load(root,name,state);if(s!=ok)return s;
    if(state.value.kind!=dword_kind)return type_mismatch;output=read32(state.value.data);recovered=state.recovered;return ok;
}
}
#endif
