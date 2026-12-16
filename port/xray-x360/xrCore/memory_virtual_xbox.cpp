#include "stdafx.h"
#include "memory_virtual_checked_xbox.h"
#ifndef _XBOX
#error This diagnostic owner is native-only; preserve the Windows implementation.
#endif

namespace {
struct sdk_query {
    bool operator()(u32 address,xr_virtual_memory::region& out,u32& error){
        MEMORY_BASIC_INFORMATION info={0};
        const SIZE_T bytes=VirtualQuery(reinterpret_cast<void*>(size_t(address)),&info,sizeof(info));
        if(!bytes){error=GetLastError();return false;}
        out.base=size_t(info.BaseAddress);out.extent=info.RegionSize;out.state=info.State;
        out.bytes=u32(bytes);out.expected=sizeof(info);return true;
    }
};
void fail_scan(const xr_virtual_memory::result& out){
    Msg("VIRTUAL_MEMORY_INVALID scan error=%u api=%u next=%I64u regions=%I64u",u32(out.error),out.api_error,out.next,out.regions);
    FATAL("cannot query native virtual memory");
}
}
XRCORE_API void vminfo(size_t* free_bytes,size_t* reserved,size_t* committed){
    if(!free_bytes||!reserved||!committed||free_bytes==reserved||free_bytes==committed||reserved==committed){
        Msg("VIRTUAL_MEMORY_INVALID output_arguments");FATAL("invalid native virtual memory outputs");return;
    }
    sdk_query query;
    const xr_virtual_memory::result out=xr_virtual_memory::scan(query);
    if(out.error!=xr_virtual_memory::success){fail_scan(out);return;}
    *free_bytes=size_t(out.free_bytes);*reserved=size_t(out.reserved_bytes);*committed=size_t(out.committed_bytes);
}
XRCORE_API void log_vminfo(){
    sdk_query query;
    const xr_virtual_memory::result out=xr_virtual_memory::scan(query);
    // Hardware can reject address zero before returning any regions. This
    // report runs from LoadEnd and has no totals to publish in that case.
    if(out.error==xr_virtual_memory::empty_query &&
        out.api_error==ERROR_INVALID_PARAMETER && out.next==0 && out.regions==0){
        Msg("VIRTUAL_MEMORY_UNAVAILABLE api=%u start=0 regions=0",out.api_error);
        return;
    }
    if(out.error!=xr_virtual_memory::success){fail_scan(out);return;}
    Msg("* [xbox360 VirtualQuery]: free[%u K], reserved[%u K], committed[%u K]; prefix_bytes=%I64u regions=%I64u termination=%u",
        u32(out.free_bytes/1024),u32(out.reserved_bytes/1024),u32(out.committed_bytes/1024),out.next,out.regions,out.api_error);
}
