#pragma once
#include "vertex_batch_windows.h"

// Mirror the reader's first eager fill and the subsequent logical windows.
struct VertexWindowCost {
    VertexBatchWindows windows;
    bool extentAtSeek;
    unsigned first, end, limit, storage, reads, seeks, bytes;

    void map(unsigned at, unsigned requiredEnd) {
        const unsigned available=limit-at;
        const unsigned length=available<VertexBatchWindows::page ? available : VertexBatchWindows::page;
        const VertexBatchWindows::Plan plan=windows.prepare(at,length,requiredEnd,limit,storage);
        reads+=plan.bytes!=0;
        seeks+=plan.seek;
        bytes+=plan.bytes;
        first=at;
        end=at+length;
    }

    void demand(unsigned at,unsigned size) {
        const unsigned requiredEnd=at+size;
        if (at<first || at>end) map(at,extentAtSeek && size ? requiredEnd : 0);
        while (end<requiredEnd) map(end,requiredEnd);
    }

    bool improves(const VertexWindowCost& direct) const {
        return reads<=direct.reads && seeks<=direct.seeks && bytes<=direct.bytes &&
            (reads<direct.reads || seeks<direct.seeks);
    }
};
