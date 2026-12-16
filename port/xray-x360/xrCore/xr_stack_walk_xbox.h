#ifndef XR_STACK_WALK_XBOX_H
#define XR_STACK_WALK_XBOX_H
#ifdef _XBOX
#include <ppcintrinsics.h>
#endif

namespace xr_stack_xbox {
enum stop_reason {end_chain,misaligned_sp,unreadable_sp,invalid_parent,
    misaligned_parent,span_limit,unreadable_lr,zero_pc,misaligned_pc,depth_limit,
    invalid_output,changed_capture_slot,unmapped_pc};
inline const char* reason_name(stop_reason reason){
    const char* names[]={"end_chain","misaligned_sp","unreadable_sp","invalid_parent",
        "misaligned_parent","span_limit","unreadable_lr","zero_pc","misaligned_pc",
        "depth_limit","invalid_output","changed_capture_slot","unmapped_pc"};
    return u32(reason)<sizeof(names)/sizeof(names[0])?names[reason]:"unknown";
}
template<class Reader> u32 walk(Reader& reader,u32 sp,u32* output,u32 capacity,stop_reason& reason){
    if(!output&&capacity){reason=invalid_output;return 0;}
    const u32 limit=capacity<64?capacity:64;u32 count=0;
    while(count<limit){
        if(!sp){reason=end_chain;return count;}
        if(sp&15){reason=misaligned_sp;return count;}
        u32 parent=0;if(!reader.word(sp,parent)){reason=unreadable_sp;return count;}
        if(!parent){reason=end_chain;return count;}
        if(parent<=sp){reason=invalid_parent;return count;}
        if(parent&15){reason=misaligned_parent;return count;}
        if(parent-sp>0x100000u){reason=span_limit;return count;}
        u32 pc=0;if(!reader.word(parent-8,pc)){reason=unreadable_lr;return count;}
        if(!pc){reason=zero_pc;return count;}
        if(pc&3){reason=misaligned_pc;return count;}
        if(!reader.pc(pc)){reason=unmapped_pc;return count;}
        output[count++]=pc;sp=parent;
    }
    reason=depth_limit;return count;
}
#ifdef _XBOX
// Verified XDK ABI; no stack allocation or LR change. Debug may home r3.
__declspec(naked) static void current_sp(volatile u32* output){
    __emit(0x90230000); // stw r1,0(r3)
    __emit(0x4e800020); // blr
}
#ifdef XR_STACK_TRACE_TEST_AUDIT
extern u32 reader_calls;
#endif
struct native_reader {
    static bool readable(u32 address,u32 count){
        MEMORY_BASIC_INFORMATION info;memset(&info,0,sizeof(info));
        if(VirtualQuery((const void*)address,&info,sizeof(info))!=sizeof(info)||
            info.State!=MEM_COMMIT||(info.Protect&PAGE_GUARD))return false;
        const u32 access=info.Protect&255;
        if(access!=PAGE_READONLY&&access!=PAGE_READWRITE&&access!=PAGE_WRITECOPY&&
            access!=PAGE_EXECUTE_READ&&access!=PAGE_EXECUTE_READWRITE&&access!=PAGE_EXECUTE_WRITECOPY)return false;
        const u32 base=u32(info.BaseAddress);
        return address>=base&&address-base<=info.RegionSize&&count<=info.RegionSize-(address-base);
    }
    bool word(u32 address,u32& value){
#ifdef XR_STACK_TRACE_TEST_AUDIT
        ++reader_calls;
#endif
        if(address>0xfffffffbu||!readable(address,4)||!readable(address+3,1))return false;
        memcpy(&value,(const void*)address,4);return true;
    }
    // Query only: no instruction fetch/dereference or symbolization claim.
    bool pc(u32 address){return readable(address,1);}
};
__declspec(noinline) static u32 capture(u32* output,u32 capacity,stop_reason& reason){
    volatile u32 sp=0;current_sp(&sp);const u32 start=sp;native_reader reader;
    const u32 count=walk(reader,start,output,capacity,reason);
    // Keep this frame alive through the walk; returning a tail call would retire it.
    if(sp!=start){reason=changed_capture_slot;return 0;}
    return count;
}
#endif
}
#endif
