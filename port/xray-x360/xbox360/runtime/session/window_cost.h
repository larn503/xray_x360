#pragma once
// Replay the 32 KiB geometry reader from its real current window and file position.
struct WindowCost {
    unsigned first,end,cursor,limit,fills,seeks,bytes;
    bool sparse;
    void fill(unsigned at,unsigned want) {
        if (!sparse || cursor!=at) ++seeks;
        const unsigned length=std::min(want,limit-at);
        first=at; end=cursor=at+length;
        ++fills; bytes+=length;
    }
    void demand(unsigned at,unsigned size,unsigned firstBlock) {
        if (!size) return;
        if (at<first || at>end) {
            if (sparse) first=end=at;
            else fill(at,32768);
        }
        if (first==end) {
            const unsigned want=std::min(size,std::min(firstBlock,32768u));
            fill(at,sparse ? std::max(8192u,(want+4095)&~4095u) : 32768);
        }
        while (size) {
            if (at==end) fill(at,32768);
            const unsigned used=std::min(end-at,size);
            at+=used;size-=used;
        }
    }
};
