#pragma once
namespace draw_trace {
struct Event {u32 frame,flags,first,count,offset,step;};
static Event buffer[1024];
static HANDLE file=INVALID_HANDLE_VALUE;
static u32 used,total,visit;
static void flush(){
    DWORD written=0,bytes=used*sizeof(Event);
    R_ASSERT2(WriteFile(file,buffer,bytes,&written,NULL) && written==bytes,"Mesh trace write");
    used=0;
}
static void open(u32 slots,u32 small,u32 full){
    if(!geometry_record_bank_draws())return;
    R_ASSERT2(file==INVALID_HANDLE_VALUE,"Mesh trace already open");
    char path[96];sprintf_s(path,"game:\\logs\\mesh_requests_%u.bin",visit++);
    file=CreateFileA(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    R_ASSERT2(file!=INVALID_HANDLE_VALUE,"Mesh trace open");
    Event header={0x58524431,3,slots,sizeof(Event),small,full};buffer[0]=header;used=1;total=0;
}
static void add(u32 type,u32 id,u32 first,u32 n,u32 stride,bool miss,u32 bank,u32 offset){
    if(file==INVALID_HANDLE_VALUE)return;
    Event& e=buffer[used++];e.frame=Device.dwFrame;
    e.flags=(type<<28)|(u32(Device.dwPrecacheFrame!=0)<<27)|(u32(miss)<<26)|(bank<<16)|(stride<<8)|id;
    e.first=first;e.count=n;e.offset=offset;e.step=geometry_turn_step();++total;
    if(used==1024)flush();
}
static void end(){
    if(file==INVALID_HANDLE_VALUE)return;
    Event footer={0x58524531,total,0,0,0,0};buffer[used++]=footer;flush();
    R_ASSERT2(CloseHandle(file),"Mesh trace close");file=INVALID_HANDLE_VALUE;
}
}
