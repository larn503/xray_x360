#pragma once

// Numeric traversal shared by the genuine SDK adapter and authored boundary tests.
namespace xr_virtual_memory {
enum error_code { success, empty_query, query_error, bad_region, bad_state, output_overflow };
struct region { u64 base,extent;u32 state,bytes,expected; };
struct result {
    error_code error;u32 api_error;u64 free_bytes,reserved_bytes,committed_bytes,next,regions;
    result():error(success),api_error(0),free_bytes(0),reserved_bytes(0),committed_bytes(0),next(0),regions(0){}
};
template<class Query> result scan(Query& query){
    const u64 limit=0x100000000ull;result out;
    while(out.next<limit){
        region item={0};u32 api_error=0;
        if(!query(u32(out.next),item,api_error)){
            out.api_error=api_error;
            if(!out.regions)out.error=empty_query;
            else if(api_error!=87)out.error=query_error;
            break;
        }
        if(!item.expected||item.bytes!=item.expected||item.base>=limit||item.base>out.next||
            !item.extent||item.extent>limit-item.base||item.base+item.extent<=out.next){out.error=bad_region;break;}
        const u64 end=item.base+item.extent,span=end-out.next;
        if(item.state==0x10000)out.free_bytes+=span;
        else if(item.state==0x2000)out.reserved_bytes+=span;
        else if(item.state==0x1000)out.committed_bytes+=span;
        else {out.error=bad_state;break;}
        out.next=end;++out.regions;
    }
    if(out.error==success&&(out.free_bytes>0xffffffffull||out.reserved_bytes>0xffffffffull||out.committed_bytes>0xffffffffull))out.error=output_overflow;
    return out;
}
}
