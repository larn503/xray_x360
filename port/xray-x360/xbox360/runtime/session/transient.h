#pragma once

// Reuse a small subset of existing banks during a burst of cache misses.
// Store byte positions, since ordinary allocations can coalesce extent nodes.
struct TransientRange {
    unsigned firstBank, relativeBank, cursor, lastFrame;
    bool initialized;

    static bool lowPriority(unsigned source,unsigned first,unsigned denominator) {
        unsigned h=(first ^ (source*2654435761u))*2246822519u;
        return ((h^(h>>16))%denominator)==0;
    }
    template<class Pool>
    static void drawCold(Pool& pool,unsigned slot) {
        typename Pool::Extent& e=pool.nodes[slot];
        e.hazard=++pool.clock;
        if(slot==pool.oldest)return;
        if(slot==pool.newest)pool.newest=e.left;
        pool.unlink(slot,pool.oldest);
        e.right=(unsigned short)pool.oldest;
        pool.nodes[pool.oldest].left=(unsigned short)slot;
        pool.oldest=slot;
    }

    template<class Pool>
    unsigned release(Pool& pool, unsigned frame, unsigned bytes, unsigned stride,
                     unsigned limit, unsigned& diverted, unsigned batch=0) {
        if (!initialized || frame-lastFrame>8) {
            initialized=true;
            firstBank=pool.bankOf(pool.oldest);
            relativeBank=cursor=0;
        }
        lastFrame=frame;
        const unsigned count=limit<pool.banks ? limit : pool.banks;
        unsigned begin=(cursor+stride-1)/stride*stride;
        if (begin+bytes>Pool::bytesPerBank) {
            relativeBank=(relativeBank+1)%count;
            begin=0;
        }
        const unsigned bank=(firstBank+relativeBank)%pool.banks;
        const unsigned need=begin+bytes;
        const unsigned end=batch ? ((need+batch-1)/batch)*batch : need;
        const unsigned tile=pool.Tile;
        cursor=(end+tile-1)/tile*tile;
        unsigned slot=1+bank;
        unsigned removed=0;
        while (slot && pool.offsetOf(slot)<end) {
            const unsigned next=pool.next(slot);
            if (pool.nodes[slot].serial && (!next || pool.offsetOf(next)>begin)) {
                // retire() can absorb the free extent immediately to the right.
                const unsigned following=next && !pool.nodes[next].serial ? pool.next(next) : next;
                diverted+=slot!=pool.oldest;
                pool.retire(slot);
                ++removed;
                slot=following;
            } else slot=next;
        }
        return removed;
    }
};
