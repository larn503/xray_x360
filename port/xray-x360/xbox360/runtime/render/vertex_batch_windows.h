#pragma once

// Store recent physical extents in 96 KiB per active chunk. A logical window
// may reuse an old prefix and continue reading at the end of that prefix.
struct VertexBatchWindows {
    enum { page=32768, capacity=3*page, maxRanges=32 };
    struct Range { unsigned first,length,offset,span; };
    struct Plan {
        unsigned prefixOffset,prefixBytes,physicalOffset,bytes;
        bool seek;
    };
    Range ranges[maxRanges];
    unsigned cursor,used,head;
    void reset(unsigned initial){cursor=initial;used=head=0;}

    Plan prepare(unsigned pos,unsigned length,unsigned requiredEnd,unsigned limit,unsigned storage=capacity) {
        Plan plan={};
        for(unsigned i=0;i<used;++i) {
            const Range& range=ranges[i];
            if(pos<range.first || pos-range.first>=range.length)continue;
            const unsigned skip=pos-range.first,available=range.length-skip;
            const unsigned take=length<available?length:available;
            if(take>plan.prefixBytes){
                plan.prefixBytes=take;plan.prefixOffset=range.offset+skip;
                if(take==length)return plan;
            }
        }
        if(!length)return plan;
        const unsigned at=pos+plan.prefixBytes;
        unsigned total=length-plan.prefixBytes;
        while(total<=capacity-page && at+total<requiredEnd && total<limit-at) {
            const unsigned remaining=limit-at-total;
            total+=remaining<page?remaining:page;
        }
        plan.seek=cursor!=at;cursor=at+total;plan.bytes=total;
        const unsigned span=(total+127u)&~127u;
        if(span>storage-head)head=0;
        unsigned keep=0;
        for(unsigned j=0;j<used;++j) {
            const Range& r=ranges[j];
            if(head>=r.offset+r.span || head+span<=r.offset)ranges[keep++]=r;
        }
        if(keep==maxRanges) {
            for(unsigned j=1;j<keep;++j)ranges[j-1]=ranges[j];
            --keep;
        }
        Range& r=ranges[keep];r.first=at;r.length=total;r.offset=head;r.span=span;
        plan.physicalOffset=head;head+=span;used=keep+1;
        return plan;
    }
};
