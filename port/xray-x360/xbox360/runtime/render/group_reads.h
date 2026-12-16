#pragma once

// Raw on-disk bytes for the current material group. Never stores GPU locations.
extern "C" bool preview_batch_reads();
struct GroupReads {
    enum { maxItems=64, maxCapacity=256*1024, maxGap=4096 };
    struct Range {
        unsigned first,end,offset;
        bool operator<(const Range& r) const {
            return first!=r.first ? first<r.first : end<r.end;
        }
    };
    static unsigned capacity(){return preview_batch_reads()?maxCapacity:128u*1024;}
    Range wanted[maxItems], ready[maxItems];
    unsigned count, readyCount;
    unsigned char bytes[maxCapacity];

    void reset() { count=readyCount=0; }
    void add(unsigned first,unsigned size) {
        if (!size || size>capacity() || count==maxItems || first+size<first) return;
        Range& r=wanted[count++];
        r.first=first; r.end=first+size; r.offset=0;
    }
    template<class Reader> void fetch(Reader& reader) {
        if (count<2) return;
        std::sort(wanted,wanted+count);
        unsigned used=0;
        for (unsigned i=0;i<count;) {
            const unsigned first=wanted[i].first;
            unsigned end=wanted[i++].end;
            bool joined=false;
            while (i<count) {
                const Range& next=wanted[i];
                if (next.first>end && next.first-end>maxGap) break;
                const unsigned last=next.end>end ? next.end : end;
                if (last-first>capacity()-used) break;
                joined |= next.first!=first || next.end!=end;
                end=last;
                ++i;
            }
            if (!joined) continue;
            Range& run=ready[readyCount++];
            run.first=first; run.end=end; run.offset=used;
            reader.seek(first);
            reader.r(bytes+used,end-first);
            used+=end-first;
        }
    }
    const unsigned char* lookup(unsigned pos,unsigned size) const {
        for (unsigned i=0;i<readyCount;++i) {
            const Range& r=ready[i];
            if (pos<r.first) break;
            if (pos<r.end && size<=r.end-pos) return bytes+r.offset+(pos-r.first);
        }
        return 0;
    }
};
