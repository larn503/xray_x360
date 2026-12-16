#pragma once
#if !defined(_XBOX) || !defined(XRCORE_STATIC) || !defined(XR_NATIVE_CORE_LIFETIME_AUDIT)
#error Optional private native Core lifetime diagnostic only.
#endif

extern "C" void* _ReturnAddress(void);
#pragma intrinsic(_ReturnAddress)

namespace {
struct lifetime_row { void* pointer; u32 bytes,caller,epoch; };
const u32 lifetime_capacity=1u<<19;
lifetime_row lifetime_rows[lifetime_capacity]={0};
volatile LONG lifetime_lock=0;
u32 lifetime_epoch=0,lifetime_errors=0,lifetime_overflow=0;
void lifetime_enter(){while(InterlockedCompareExchange(&lifetime_lock,1,0))Sleep(0);}
void lifetime_leave(){InterlockedExchange(&lifetime_lock,0);}
struct lifetime_operation {
    lifetime_operation(){lifetime_enter();}
    ~lifetime_operation(){lifetime_leave();}
};
void lifetime_change(void* old_pointer,void* new_pointer,u32 bytes,u32 caller)
{
    // The caller serializes the CRT operation and pointer registration together:
    // realloc may otherwise free an address that another thread already reuses.
    if(old_pointer){
        u32 index=((u32(old_pointer)>>4)*2654435761u)&(lifetime_capacity-1);bool found=false;
        for(u32 n=0;n<lifetime_capacity;++n,index=(index+1)&(lifetime_capacity-1)){
            lifetime_row& row=lifetime_rows[index];if(!row.pointer)break;
            if(row.pointer==old_pointer){row.pointer=(void*)1;found=true;break;}
        }
        if(!found)++lifetime_errors;
    }
    if(new_pointer){
        u32 index=((u32(new_pointer)>>4)*2654435761u)&(lifetime_capacity-1),vacant=lifetime_capacity;
        for(u32 n=0;n<lifetime_capacity;++n,index=(index+1)&(lifetime_capacity-1)){
            lifetime_row& row=lifetime_rows[index];
            if(row.pointer==new_pointer){++lifetime_errors;return;}
            if(row.pointer==(void*)1 && vacant==lifetime_capacity)vacant=index;
            if(!row.pointer){if(vacant==lifetime_capacity)vacant=index;break;}
        }
        if(vacant!=lifetime_capacity){lifetime_row& row=lifetime_rows[vacant];row.pointer=new_pointer;row.bytes=bytes;row.caller=caller;row.epoch=lifetime_epoch;}
        else {++lifetime_overflow;}
    }
}
bool lifetime_write(HANDLE file,const char* row,u32 bytes)
{
    DWORD written=0;return WriteFile(file,row,bytes,&written,NULL) && written==bytes;
}
}
extern "C" void xr_native_lifetime_begin()
{
    lifetime_enter();++lifetime_epoch;lifetime_leave();
}
extern "C" bool xr_native_lifetime_dump(LPCSTR path)
{
    HANDLE file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return false;
    lifetime_enter();char text[256];u64 bytes=0,blocks=0,epoch_bytes=0,epoch_blocks=0;
    for(u32 n=0;n<lifetime_capacity;++n){const lifetime_row& row=lifetime_rows[n];if(u32(row.pointer)<=1)continue;
        bytes+=row.bytes;++blocks;if(row.epoch==lifetime_epoch){epoch_bytes+=row.bytes;++epoch_blocks;}}
    int length=sprintf_s(text,sizeof(text),"LIFETIME epoch=%u capacity=%u errors=%u overflow=%u bytes=%I64u blocks=%I64u epoch_bytes=%I64u epoch_blocks=%I64u\n",lifetime_epoch,lifetime_capacity,lifetime_errors,lifetime_overflow,bytes,blocks,epoch_bytes,epoch_blocks);
    bool ok=length>0 && lifetime_write(file,text,u32(length));
    for(u32 n=0;n<lifetime_capacity && ok;++n){const lifetime_row& row=lifetime_rows[n];
        if(u32(row.pointer)<=1 || row.epoch!=lifetime_epoch)continue;
        u32 words[4]={0};memcpy(words,row.pointer,row.bytes<sizeof(words)?row.bytes:sizeof(words));
        length=sprintf_s(text,sizeof(text),"LIVE pointer=%08x bytes=%u caller=%08x epoch=%u words=%08x,%08x,%08x,%08x\n",u32(row.pointer),row.bytes,row.caller,row.epoch,words[0],words[1],words[2],words[3]);
        ok=length>0 && lifetime_write(file,text,u32(length));
    }
    const bool complete=!lifetime_errors && !lifetime_overflow;lifetime_leave();
    const BOOL closed=CloseHandle(file);return ok && closed && complete;
}
