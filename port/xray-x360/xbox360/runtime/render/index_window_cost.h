#pragma once
#include "../memory/chunk_windows.h"

// Simulate a sparse index stream from a copy of its live logical and physical windows.
struct IndexWindowCost {
    ChunkWindows windows;
    unsigned first,end,limit,reads,seeks,bytes;
    bool betterBatch(const IndexWindowCost& best,const IndexWindowCost& baseline) const {
        if (seeks>=best.seeks || reads>best.reads) return false;
        if (bytes<=best.bytes) return true;
        const unsigned saved=best.seeks-seeks;
        return bytes-best.bytes<=24576u*saved &&
            (bytes<=baseline.bytes || bytes-baseline.bytes<=49152u);
    }
    void demand(unsigned at,unsigned size,unsigned firstBlock=32768) {
        if (!size) return;
        const unsigned requiredEnd=at+size;
        if (at<first || at>end) first=end=at;
        while (at<requiredEnd) {
            if (at==end) {
                unsigned length=ChunkWindows::page;
                if (first==end) {
                    unsigned want=requiredEnd-at;
                    if(want>firstBlock)want=firstBlock;
                    if(want>length)want=length;
                    length=(want+4095u)&~4095u;
                    if (length<8192) length=8192;
                }
                if (length>limit-at) length=limit-at;
                ChunkWindows::Plan plan=windows.prepare(at,length,requiredEnd,limit);
                reads+=plan.bytes!=0; seeks+=plan.seek; bytes+=plan.bytes;
                first=at; end=at+length;
            }
            at=end<requiredEnd ? end : requiredEnd;
        }
    }
};
