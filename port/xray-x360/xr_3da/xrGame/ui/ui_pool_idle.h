#pragma once
#include <stddef.h>
#include <string.h>

namespace xr_ui_pool_idle {
// The caller owns the block-pointer array and supplies its actual length.
// Links are inspected only after validating a node's complete owned span.
// This function never mutates a pool, including on a rejected/busy pool.
template<class T> const char* validate(T* const* blocks,size_t count,
    const T* head,size_t granularity,size_t& visited)
{
    visited=0;const size_t limit=~size_t(0);
    if(sizeof(T)<sizeof(T*))return "node_stride";
    if(!granularity || granularity>limit/sizeof(T))return "block_extent";
    if(count>limit/granularity)return "node_count";
    if(count && !blocks)return "block_array";
    const size_t span=granularity*sizeof(T),total=count*granularity;
    for(size_t i=0;i<count;++i){
        const size_t base=reinterpret_cast<size_t>(blocks[i]);
        if(!base || base>limit-(span-1))return "block_range";
        for(size_t j=0;j<i;++j){
            const size_t other=reinterpret_cast<size_t>(blocks[j]);
            if(base>=other?base-other<span:other-base<span)return "overlapping_blocks";
        }
    }
    while(head){
        if(visited>=total)return "cycle_or_excess";
        const size_t address=reinterpret_cast<size_t>(head);bool owned=false;
        for(size_t i=0;i<count;++i){
            const size_t base=reinterpret_cast<size_t>(blocks[i]);
            if(address>=base && address-base<span && (address-base)%sizeof(T)==0){owned=true;break;}
        }
        if(!owned)return "foreign_or_misaligned";
        const T* next=NULL;memcpy(&next,head,sizeof(next));head=next;++visited;
    }
    return visited==total?NULL:"outstanding_nodes";
}
}
