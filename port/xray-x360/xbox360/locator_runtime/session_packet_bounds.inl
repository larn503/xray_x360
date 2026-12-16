// Contract-frozen failure-atomicity cases. Legacy absence is a safe FAIL.
struct bounds_result {u32 available,cases,passed,packet_size;char first_failure[64];};
static void bounds_case(bounds_result& r,bool ok,LPCSTR name)
{
    ++r.cases;if(ok)++r.passed;else if(!r.first_failure[0])strcpy_s(r.first_failure,sizeof(r.first_failure),name);
}
static bounds_result bounds_fixture()
{
    bounds_result r;ZeroMemory(&r,sizeof(r));r.packet_size=sizeof(NET_Packet);
#ifdef XR_NET_PACKET_CHECKED_API
    r.available=1;
    struct guarded_packet {u32 before;NET_Packet p;u32 after;} g;
    struct guarded_output {u32 before;u8 bytes[8192];u32 after;} target;
    u8 source[8193],snapshot[sizeof(NET_Packet)],output_before[8192];
    memset(source,0x5a,sizeof(source));memset(&g,0,sizeof(g));memset(&target,0xcc,sizeof(target));
    g.before=target.before=0x13579bdf;g.after=target.after=0x2468ace0;g.p.timeReceive=0x10203040;
#define SNAPSHOT() do{CopyMemory(snapshot,&g.p,sizeof(g.p));CopyMemory(output_before,target.bytes,sizeof(output_before));}while(0)
#define ATOMIC() (!memcmp(snapshot,&g.p,sizeof(g.p))&&!memcmp(output_before,target.bytes,sizeof(output_before)))
    bounds_case(r,g.p.try_construct(source,8192)&&g.p.B.count==8192&&g.p.r_pos==0&&!memcmp(g.p.B.data,source,8192)&&g.p.timeReceive==0x10203040,"construct_exact");
    SNAPSHOT();bounds_case(r,!g.p.try_construct(source,8193)&&ATOMIC(),"construct_oversize");
    SNAPSHOT();bounds_case(r,!g.p.try_construct(NULL,1)&&ATOMIC(),"construct_null");
    bounds_case(r,g.p.try_construct(NULL,0)&&g.p.B.count==0&&g.p.r_pos==0,"construct_empty");
    SNAPSHOT();bounds_case(r,g.p.try_read(NULL,0)&&ATOMIC(),"read_zero");
    SNAPSHOT();bounds_case(r,!g.p.try_read(target.bytes,1)&&ATOMIC(),"read_empty");
    g.p.try_construct(source,6);bounds_case(r,g.p.try_read(target.bytes,6)&&g.p.r_pos==6&&!memcmp(target.bytes,source,6),"read_exact");
    SNAPSHOT();bounds_case(r,!g.p.try_read(target.bytes,1)&&ATOMIC(),"read_past_end");
    SNAPSHOT();bounds_case(r,!g.p.try_read(target.bytes,0xffffffff)&&ATOMIC(),"read_overflow");
    g.p.try_construct(source,6);SNAPSHOT();bounds_case(r,!g.p.try_read(NULL,1)&&ATOMIC(),"read_null");
    g.p.r_pos=7;SNAPSHOT();bounds_case(r,!g.p.try_read(target.bytes,1)&&ATOMIC(),"read_bad_cursor");
    g.p.r_pos=0;g.p.B.count=8193;SNAPSHOT();bounds_case(r,!g.p.try_read(target.bytes,1)&&ATOMIC(),"read_bad_count");
    g.p.try_construct(NULL,0);bounds_case(r,g.p.try_write(source,8191)&&g.p.B.count==8191&&!memcmp(g.p.B.data,source,8191),"write_max");
    SNAPSHOT();bounds_case(r,!g.p.try_write(source,1)&&ATOMIC(),"write_limit");
    SNAPSHOT();bounds_case(r,!g.p.try_write(source,0xffffffff)&&ATOMIC(),"write_overflow");
    g.p.try_construct(NULL,0);SNAPSHOT();bounds_case(r,!g.p.try_write(NULL,1)&&ATOMIC(),"write_null");
    g.p.B.count=8193;SNAPSHOT();bounds_case(r,!g.p.try_write(source,1)&&ATOMIC(),"write_bad_count");
    g.p.try_construct(source,6);const u8 patch[]={0x12,0x34};
    bounds_case(r,g.p.try_patch(4,patch,2)&&g.p.B.data[4]==0x12&&g.p.B.data[5]==0x34&&g.p.B.count==6,"patch_exact");
    SNAPSHOT();bounds_case(r,!g.p.try_patch(5,patch,2)&&ATOMIC(),"patch_past_end");
    SNAPSHOT();bounds_case(r,!g.p.try_patch(0xffffffff,patch,2)&&ATOMIC(),"patch_overflow");
    bounds_case(r,g.p.try_seek(2)&&g.p.r_pos==2,"seek_inside");
    bounds_case(r,g.p.try_seek(6)&&g.p.r_pos==6,"seek_end");
    SNAPSHOT();bounds_case(r,!g.p.try_seek(7)&&ATOMIC(),"seek_past_end");
    SNAPSHOT();bounds_case(r,!g.p.try_seek(0xffffffff)&&ATOMIC(),"seek_overflow");
    g.p.try_seek(2);bounds_case(r,g.p.try_advance(4)&&g.p.r_pos==6,"advance_end");
    SNAPSHOT();bounds_case(r,!g.p.try_advance(1)&&ATOMIC(),"advance_past_end");
    SNAPSHOT();bounds_case(r,!g.p.try_advance(0xffffffff)&&ATOMIC(),"advance_overflow");
    const u8 normal[]={'a','b',0};g.p.try_construct(normal,sizeof(normal));
    bounds_case(r,g.p.try_stringZ((LPSTR)target.bytes,3)&&!strcmp((LPCSTR)target.bytes,"ab")&&g.p.r_pos==3,"string_normal");
    const u8 empty[]={0};g.p.try_construct(empty,1);bounds_case(r,g.p.try_stringZ((LPSTR)target.bytes,1)&&target.bytes[0]==0&&g.p.r_pos==1,"string_empty");
    const u8 last[]={'a','b','c',0};g.p.try_construct(last,4);bounds_case(r,g.p.try_stringZ((LPSTR)target.bytes,4)&&!strcmp((LPCSTR)target.bytes,"abc")&&g.p.r_pos==4,"string_last_terminator");
    g.p.try_construct(normal,2);g.p.B.data[2]=0;SNAPSHOT();bounds_case(r,!g.p.try_stringZ((LPSTR)target.bytes,8)&&ATOMIC(),"string_outside_nul");
    g.p.try_construct(normal,3);SNAPSHOT();bounds_case(r,!g.p.try_stringZ((LPSTR)target.bytes,2)&&ATOMIC(),"string_small_destination");
    SNAPSHOT();bounds_case(r,!g.p.try_stringZ(NULL,3)&&ATOMIC(),"string_null_destination");
    g.p.try_construct(NULL,0);SNAPSHOT();bounds_case(r,!g.p.try_stringZ((LPSTR)target.bytes,8)&&ATOMIC(),"string_empty_payload");
    bounds_case(r,g.before==0x13579bdf&&g.after==0x2468ace0&&target.before==0x13579bdf&&target.after==0x2468ace0,"all_canaries");
    bounds_case(r,sizeof(NET_Packet)==8204,"unchanged_packet_layout");
#undef SNAPSHOT
#undef ATOMIC
#endif
    return r;
}
