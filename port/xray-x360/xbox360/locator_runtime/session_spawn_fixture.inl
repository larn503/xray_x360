// Synthetic generic-envelope preflight only, not class-specific spawn execution.
#include "../../xrNetServer/NET_SpawnEnvelope.h"
struct spawn_result {u32 cases,passed;char first_failure[64];};
static const u8 spawn_golden[]={0x01,0x00,0x61,0x63,0x74,0x6f,0x72,0x00,0x00,0x01,0xfe,0x00,0x00,0x80,0x3f,0x00,0x00,0x00,0x40,0x00,0x00,0x40,0x40,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x3f,0x00,0x00,0x80,0xbf,0x78,0x56,0x34,0x12,0xff,0xff,0xff,0xff,0x29,0x00,0x76,0x00,0x05,0x00,0x00,0x00,0xef,0xbe,0x06,0x00,0xde,0xad,0xbe,0xef};
static void spawn_case(spawn_result& r,bool valid,LPCSTR name) {
    ++r.cases;if(valid)++r.passed;else if(!r.first_failure[0])strcpy_s(r.first_failure,sizeof(r.first_failure),name);
}
static bool spawn_rejected(const void* bytes,u32 count) {
    xr_spawn::envelope result,before;memset(&result,0xcc,sizeof(result));CopyMemory(&before,&result,sizeof(result));
    LPCSTR reason=NULL;return !xr_spawn::validate118(bytes,count,result,reason)&&reason&&!memcmp(&result,&before,sizeof(result));
}
static u32 spawn_strings(u8* bytes,u32 section,u32 replacement) {
    bytes[0]=1;bytes[1]=0;memset(bytes+2,'a',section);bytes[2+section]=0;
    memset(bytes+3+section,'b',replacement);bytes[3+section+replacement]=0;
    CopyMemory(bytes+4+section+replacement,spawn_golden+9,50);return 54+section+replacement;
}
static spawn_result spawn_fixture() {
    spawn_result r;ZeroMemory(&r,sizeof(r));
    struct guarded {u32 before;u8 bytes[8193];u32 after;} g;
    ZeroMemory(&g,sizeof(g));g.before=0x13579bdf;g.after=0x2468ace0;
    xr_spawn::envelope value;LPCSTR reason=NULL;
    CopyMemory(g.bytes,spawn_golden,sizeof(spawn_golden));
    spawn_case(r,xr_spawn::validate118(g.bytes,59,value,reason)&&!reason&&!strcmp(value.section,"actor")&&value.replacement_bytes==1&&value.game_id==1&&value.rp==254&&value.respawn==0x5678&&value.id==0x1234&&value.parent==0xffff&&value.phantom==0xffff&&value.flags==0x29&&value.version==118&&value.script_version==5&&value.custom_bytes==0&&value.spawn_id==0xbeef&&value.state_offset==53&&value.state_bytes==6&&value.trailing_bytes==0,"exact_fields");
    for(u32 prefix=0;prefix<59;++prefix)spawn_case(r,spawn_rejected(g.bytes,prefix),"truncated_prefix");
    spawn_case(r,spawn_rejected(NULL,59),"null");spawn_case(r,spawn_rejected(g.bytes,8193),"oversize");
    g.bytes[0]=2;spawn_case(r,spawn_rejected(g.bytes,59),"message_type");
    memset(g.bytes,0xaa,59);g.bytes[0]=1;g.bytes[1]=0;spawn_case(r,spawn_rejected(g.bytes,59),"unterminated_section");
    CopyMemory(g.bytes,spawn_golden,59);g.bytes[2]=0;spawn_case(r,spawn_rejected(g.bytes,59),"empty_section");
    u32 count=spawn_strings(g.bytes,64,0);spawn_case(r,spawn_rejected(g.bytes,count),"section_capacity");
    count=spawn_strings(g.bytes,5,256);spawn_case(r,spawn_rejected(g.bytes,count),"replacement_capacity");
    CopyMemory(g.bytes,spawn_golden,59);g.bytes[43]&=~32;spawn_case(r,spawn_rejected(g.bytes,59),"missing_version_flag");
    CopyMemory(g.bytes,spawn_golden,59);g.bytes[45]=117;spawn_case(r,spawn_rejected(g.bytes,59),"old_version");
    g.bytes[45]=119;spawn_case(r,spawn_rejected(g.bytes,59),"new_version");
    CopyMemory(g.bytes,spawn_golden,59);g.bytes[49]=g.bytes[50]=255;spawn_case(r,spawn_rejected(g.bytes,59),"client_data_bounds");
    const u16 invalid_sizes[]={0,1,7,0xffff};
    for(u32 i=0;i<4;++i){CopyMemory(g.bytes,spawn_golden,59);g.bytes[53]=u8(invalid_sizes[i]&255);g.bytes[54]=u8(invalid_sizes[i]>>8);spawn_case(r,spawn_rejected(g.bytes,59),"state_size_bounds");}
    for(u32 f=0;f<6;++f)for(u32 kind=0;kind<2;++kind){
        CopyMemory(g.bytes,spawn_golden,59);const u32 at=11+f*4;g.bytes[at]=g.bytes[at+1]=0;g.bytes[at+2]=kind?0xc0:0x80;g.bytes[at+3]=0x7f;
        spawn_case(r,spawn_rejected(g.bytes,59),"nonfinite_transform");
    }
    count=spawn_strings(g.bytes,63,255);spawn_case(r,xr_spawn::validate118(g.bytes,count,value,reason)&&strlen(value.section)==63&&value.replacement_bytes==256,"string_capacity_endpoints");
    CopyMemory(g.bytes,spawn_golden,59);g.bytes[53]=2;spawn_case(r,xr_spawn::validate118(g.bytes,55,value,reason)&&value.state_bytes==2,"empty_generic_state");
    CopyMemory(g.bytes,spawn_golden,59);g.bytes[43]|=64;g.bytes[59]=0x42;spawn_case(r,xr_spawn::validate118(g.bytes,60,value,reason)&&value.trailing_bytes==1,"separate_update_extent");
    CopyMemory(g.bytes,spawn_golden,59);const u32 state_size=8192-53;g.bytes[53]=u8(state_size&255);g.bytes[54]=u8(state_size>>8);
    spawn_case(r,xr_spawn::validate118(g.bytes,8192,value,reason)&&value.state_bytes==state_size&&!value.trailing_bytes,"max_packet");
    spawn_case(r,g.before==0x13579bdf&&g.after==0x2468ace0&&!memcmp(spawn_golden,"\x01\x00" "actor",7),"canaries");
    return r;
}
