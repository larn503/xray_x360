#pragma once
// A miss for a mesh actually drawn last frame signals pressure on the live set.
struct RecentPressure {
    unsigned frame,bytes,previousBytes;
    unsigned long long start,previousStart;
    void begin(unsigned current,unsigned long long stamp) {
        if(frame==current)return;
        const bool consecutive=current-frame==1;
        previousBytes=consecutive ? bytes : 0;
        previousStart=consecutive ? start : stamp;
        frame=current;bytes=0;start=stamp;
    }
    void miss(unsigned size) {
        if(bytes<64*1024*1024)bytes+=size;
    }
    static unsigned tier(unsigned long long stamp,unsigned long long prev,unsigned long long now) {
        if(stamp<=prev)return 0;
        return stamp>now ? 1 : 2;
    }
    template<class Pool>
    unsigned reclaim(Pool& pool,unsigned bytesNeeded,unsigned stride,unsigned& diverted) const {
        // Try stale seeds and already-submitted draws. Retiring does not discard
        // their GPU hazard; claim() still fences before reusing the extent.
        unsigned best[24],bestCount=0,bestTier=0,bestTiles=0;
        for(unsigned side=0;side<2;++side) {
            unsigned seed=side ? pool.newest : pool.oldest;
            for(unsigned s=0;seed && s<4;++s,seed=side ? pool.nodes[seed].left : pool.nodes[seed].right) {
                unsigned list[24],n=1,left=seed,right=seed,tiles=pool.nodes[seed].tiles;
                unsigned rank=tier(pool.nodes[seed].hazard,previousStart,start);
                list[0]=seed;
                for(;;) {
                    unsigned a=pool.nodes[left].previous,b=pool.next(right);
                    if(a && !pool.nodes[a].serial){left=a;a=pool.nodes[a].previous;}
                    if(b && !pool.nodes[b].serial){right=b;b=pool.next(b);}
                    const unsigned begin=pool.offsetOf(left);
                    const unsigned end=pool.offsetOf(right)+pool.nodes[right].tiles*(pool.Tile);
                    const unsigned aligned=(begin+stride-1)/stride*stride;
                    if(bestCount && (rank>bestTier || (rank==bestTier && tiles>=bestTiles)))break;
                    if(aligned<=end && bytesNeeded<=end-aligned) {
                        bestCount=n;bestTier=rank;bestTiles=tiles;
                        for(unsigned i=0;i<n;++i)best[i]=list[i];
                        break;
                    }
                    if(n==24 || (!a && !b))break;
                    const unsigned ra=a ? tier(pool.nodes[a].hazard,previousStart,start) : 3;
                    const unsigned rb=b ? tier(pool.nodes[b].hazard,previousStart,start) : 3;
                    unsigned take;
                    if(ra<rb || (ra==rb && pool.nodes[a].tiles<=pool.nodes[b].tiles)){take=a;left=a;}
                    else {take=b;right=b;}
                    list[n++]=take;tiles+=pool.nodes[take].tiles;
                    const unsigned added=ra<rb ? ra : rb;
                    if(added>rank)rank=added;
                }
            }
        }
        if(!bestCount){pool.retire(pool.oldest);return 1;}
        for(unsigned i=0;i<bestCount;++i){diverted+=best[i]!=pool.oldest;pool.retire(best[i]);}
        return bestCount;
    }
};
