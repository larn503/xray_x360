#pragma once

// One extent belongs to one mesh. Free extents coalesce inside a GPU buffer.
// Metadata indices start at one; geometry and padding never cross a bank.
template<unsigned DefaultTile,unsigned NodeLimit=8192>
struct MeshPool {
    typedef unsigned long long Stamp;
    enum { bytesPerBank=2097152, maxBanks=22, bins=16 };
    struct Extent {
        unsigned short tiles, previous, left, right, following, bank, firstTile, secondChance;
        Stamp serial, hazard;
    };
    struct Grant { unsigned slot,bank,offset; Stamp serial; bool wait; };
    // A descriptor represents a contiguous range, independently of the allocation quantum.
    Extent nodes[1+NodeLimit];
    unsigned Tile,perBank,highWater,recycled,wholeGrants;
    Stamp grants,alignmentWaste,tailWaste;
    void configure(unsigned quantum){Tile=quantum;perBank=bytesPerBank/Tile;highWater=maxBanks;}
    unsigned takeNode(){
        if(recycled){unsigned i=recycled;recycled=nodes[i].following;return i;}
        return highWater<NodeLimit ? ++highWater : 0;
    }
    void recycle(unsigned i){nodes[i].serial=0;nodes[i].following=(unsigned short)recycled;recycled=i;}
    unsigned freeHead[bins], oldest, newest, banks;
    Stamp clock, drained[maxBanks];

    static unsigned group(unsigned n){unsigned g=0;while(n>1){n>>=1;++g;}return g;}
    unsigned bankOf(unsigned i) const {return nodes[i].bank;}
    unsigned offsetOf(unsigned i) const {return nodes[i].firstTile*Tile;}
    unsigned next(unsigned i) const {
        return nodes[i].following;
    }
    void unlink(unsigned i,unsigned& head) {
        Extent& e=nodes[i];
        if(e.left)nodes[e.left].right=e.right;else head=e.right;
        if(e.right)nodes[e.right].left=e.left;
        e.left=e.right=0;
    }
    void freeList(unsigned i){
        Extent& e=nodes[i];unsigned& head=freeHead[group(e.tiles)];
        e.serial=0;e.left=0;e.right=(unsigned short)head;
        if(head)nodes[head].left=(unsigned short)i;
        head=i;
    }
    void grow() {
        unsigned i=1+banks;nodes[i].bank=(unsigned short)banks++;
        Extent& e=nodes[i];e.previous=0;e.following=0;e.firstTile=0;e.tiles=(unsigned short)perBank;e.hazard=0;
        freeList(i);
    }
    unsigned find(unsigned bytes,unsigned stride,unsigned& offset) const {
        for(unsigned g=group((bytes+Tile-1)/Tile);g<bins;++g){
            for(unsigned i=freeHead[g];i;i=nodes[i].right){
                const unsigned start=offsetOf(i);
                offset=(start+stride-1)/stride*stride;
                if(bytes+offset-start<=nodes[i].tiles*Tile)return i;
            }
        }
        return 0;
    }
    // Prefer the oldest extent whose removal alone makes room for this draw.
    // A bounded search keeps hot meshes outside the eviction candidates.
    unsigned victim(unsigned bytes,unsigned stride,unsigned depth) const {
        for(unsigned i=oldest;i && depth;i=nodes[i].right,--depth) {
            const Extent& e=nodes[i];
            const unsigned left=e.previous,right=next(i);
            const unsigned start=left && !nodes[left].serial ? offsetOf(left) : offsetOf(i);
            unsigned end=offsetOf(i)+Tile*e.tiles;
            if(right && !nodes[right].serial)end+=Tile*nodes[right].tiles;
            const unsigned aligned=(start+stride-1)/stride*stride;
            if(aligned<=end && bytes<=end-aligned)return i;
        }
        return oldest;
    }
    void (*onRetire)(unsigned,Stamp);
    void retire(unsigned i){
        if(onRetire)onRetire(i,nodes[i].serial);
        Extent& e=nodes[i];
        if(newest==i)newest=e.left;
        unlink(i,oldest);e.serial=0;
        unsigned right=next(i);
        if(right && !nodes[right].serial){
            Extent& r=nodes[right];unlink(right,freeHead[group(r.tiles)]);
            e.tiles+=r.tiles;if(r.hazard>e.hazard)e.hazard=r.hazard;
            e.following=r.following;recycle(right);
        }
        unsigned left=e.previous;
        if(left && !nodes[left].serial){
            Extent& l=nodes[left];unlink(left,freeHead[group(l.tiles)]);
            l.tiles+=e.tiles;if(e.hazard>l.hazard)l.hazard=e.hazard;
            l.following=e.following;recycle(i);i=left;
        }
        unsigned after=next(i);
        if(after)nodes[after].previous=(unsigned short)i;
        freeList(i);
    }
    // Choose one contiguous region, keeping unrelated old allocations in place.
    // Only oldest-list seeds participate; inspect at most 24 occupied extents per seed.
    unsigned reclaim(unsigned bytes,unsigned stride,unsigned seeds,unsigned& diverted) {
        unsigned best[24],bestCount=0,bestLoss=0;
        Stamp bestYoungest=0;
        const unsigned original=oldest;
        for(unsigned seed=oldest;seed && seeds;seed=nodes[seed].right,--seeds) {
            unsigned list[24],n=1,left=seed,right=seed,loss=nodes[seed].tiles;
            list[0]=seed;
            Stamp youngest=nodes[seed].hazard;
            for(;;) {
                unsigned a=nodes[left].previous,b=next(right);
                if(a && !nodes[a].serial){left=a;a=nodes[a].previous;}
                if(b && !nodes[b].serial){right=b;b=next(b);}
                const unsigned start=offsetOf(left),end=offsetOf(right)+nodes[right].tiles*Tile;
                const unsigned aligned=(start+stride-1)/stride*stride;
                if(aligned<=end && bytes<=end-aligned) {
                    if(!bestCount || youngest<bestYoungest || (youngest==bestYoungest && loss<bestLoss)){
                        bestYoungest=youngest;bestLoss=loss;bestCount=n;
                        for(unsigned k=0;k<n;++k)best[k]=list[k];
                    }
                    break;
                }
                if(n==24 || (!a && !b) || (bestCount && youngest>=bestYoungest))break;
                unsigned take;
                if(!b || (a && nodes[a].hazard<=nodes[b].hazard)){take=a;left=a;}
                else {take=b;right=b;}
                if(nodes[take].hazard>youngest)youngest=nodes[take].hazard;
                loss+=nodes[take].tiles;list[n++]=take;
            }
        }
        if(!bestCount){retire(oldest);return 1;}
        for(unsigned k=0;k<bestCount;++k){diverted+=best[k]!=oldest;retire(best[k]);}
        return bestCount;
    }

    bool unsafe(unsigned slot) const {return nodes[slot].hazard>drained[bankOf(slot)];}
    // Caller must wait on this bank before writing if wait is set.
    Grant claim(unsigned i,unsigned offset,unsigned bytes) {
        Extent& e=nodes[i];unsigned end=offset-offsetOf(i)+bytes;
        unsigned n=(end+Tile-1)/Tile, after=next(i);
        unlink(i,freeHead[group(e.tiles)]);
        const unsigned ri=n<e.tiles ? takeNode() : 0;
        if(!ri && n<e.tiles)++wholeGrants;
        if(ri){
            Extent& r=nodes[ri];r.bank=e.bank;r.firstTile=(unsigned short)(e.firstTile+n);
            r.following=e.following;e.following=(unsigned short)ri;
            r.tiles=(unsigned short)(e.tiles-n);r.previous=(unsigned short)i;r.hazard=e.hazard;
            freeList(ri);
            if(after)nodes[after].previous=(unsigned short)ri;
            e.tiles=(unsigned short)n;
        }
        ++grants;alignmentWaste+=offset-offsetOf(i);tailWaste+=e.tiles*Tile-end;
        Grant g={i,bankOf(i),offset,++clock,unsafe(i)};
        e.serial=g.serial;e.hazard=0;
        e.left=(unsigned short)newest;e.right=0;
        if(newest)nodes[newest].right=(unsigned short)i;else oldest=i;
        newest=i;
        return g;
    }
    unsigned searched,switched;
    unsigned readyAlternative(unsigned original,unsigned bytes,unsigned stride,unsigned& offset){
        if(!unsafe(original))return original;
        ++searched;
        unsigned left=8;
        for(unsigned i=nodes[original].right;i && left;i=nodes[i].right,--left){
            if(unsafe(i) || nodes[i].tiles>nodes[original].tiles)continue;
            const unsigned start=offsetOf(i);
            const unsigned aligned=(start+stride-1)/stride*stride;
            if(bytes+aligned-start>nodes[i].tiles*Tile)continue;
            offset=aligned;
            ++switched;
            return i;
        }
        return original;
    }

    void finishedWait(unsigned bank){drained[bank]=clock;}
    bool resident(unsigned i,Stamp serial) const {return i && serial && nodes[i].serial==serial;}
    unsigned sampleFrame, repeatedBytes, previousBytes, lastSpike, insertions, coldDraws, triggers;
    bool guarding;
    void draw(unsigned slot,unsigned frame,unsigned bytes,bool miss,bool known,bool playing,unsigned policy) {
        if (!policy || !playing) {touch(slot);return;}
        if (frame!=sampleFrame) {
            previousBytes=(frame-sampleFrame==1) ? repeatedBytes : 0;
            repeatedBytes=0;sampleFrame=frame;
        }
        const unsigned threshold=banks*(bytesPerBank/4);
        if (miss && known && repeatedBytes<threshold)repeatedBytes+=bytes;
        if (guarding && frame-lastSpike>=12)guarding=false;
        if (previousBytes>=threshold && repeatedBytes>=threshold) {
            if(!guarding)++triggers;
            guarding=true;lastSpike=frame;
        }
        // Keep recent winners across an over-capacity scan; admit occasional
        // misses at normal priority so a new working set can replace them.
        if (!miss || !guarding || !(++insertions%32)) {touch(slot);return;}
        Extent& e=nodes[slot];e.hazard=++clock;
        ++coldDraws;
        if(slot==oldest)return;
        if(slot==newest)newest=e.left;
        unlink(slot,oldest);
        e.right=(unsigned short)oldest;nodes[oldest].left=(unsigned short)slot;
        oldest=slot;
    }

    unsigned markedReloads,postponements;
    void deferSmallReloads(){
        // Change only eviction order. The GPU hazard tracks actual draws.
        for(unsigned i=0;i<4 && oldest!=newest && nodes[oldest].secondChance;++i){
            const unsigned slot=oldest;
            Extent& e=nodes[slot];e.secondChance=0;
            unlink(slot,oldest);e.left=(unsigned short)newest;
            nodes[newest].right=(unsigned short)slot;newest=slot;
            ++postponements;
        }
    }
    void touch(unsigned i){
        Extent& e=nodes[i];e.hazard=++clock;
        if(i==newest)return;
        unlink(i,oldest);e.left=(unsigned short)newest;
        nodes[newest].right=(unsigned short)i;newest=i;
    }
};
