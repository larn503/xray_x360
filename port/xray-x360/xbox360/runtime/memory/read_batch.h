#pragma once

#include <algorithm>

// All offsets are relative to one open chunk. The read limit applies to
// each transfer, and the independent budget applies to the staging buffer.
struct GeometryReadBatch {
    enum { maxItems=64 };
    struct Request {
        unsigned first,length;
        bool operator<(const Request& other) const {
            return first!=other.first ? first<other.first : length<other.length;
        }
    };
    struct Range { unsigned first,length,offset; };
    Range ready[maxItems];
    unsigned count,used;

    bool plan(const Request* source,unsigned requests,unsigned chunkLength,
              unsigned budget,unsigned gap,unsigned readLimit) {
        count=used=0;
        if(requests>maxItems || !readLimit || (requests && !source))return false;
        Request sorted[maxItems];
        unsigned usable=0;
        for(unsigned i=0;i<requests;++i){
            const Request& input=source[i];
            if(input.first>chunkLength || input.length>chunkLength-input.first)return false;
            if(input.length && input.length<=readLimit && input.length<=budget)sorted[usable++]=input;
        }
        std::sort(sorted,sorted+usable);
        for(unsigned i=0;i<usable;){
            const unsigned first=sorted[i].first;
            unsigned end=first+sorted[i++].length;
            if(end-first>budget-used)continue;
            while(i<usable){
                const Request& next=sorted[i];
                if(next.first>end && next.first-end>gap)break;
                const unsigned extended=(std::max)(end,next.first+next.length);
                if(extended-first>readLimit || extended-first>budget-used)break;
                end=extended;
                ++i;
            }
            Range& output=ready[count++];
            output.first=first;
            output.length=end-first;
            output.offset=used;
            used+=output.length;
        }
        return true;
    }

    const Range* lookup(unsigned first,unsigned length) const {
        if(!length)return 0;
        for(unsigned i=0;i<count;++i){
            const Range& range=ready[i];
            if(first<range.first)break;
            const unsigned offset=first-range.first;
            if(offset<range.length && length<=range.length-offset)return &range;
        }
        return 0;
    }
};
