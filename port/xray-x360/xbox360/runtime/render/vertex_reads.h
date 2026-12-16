// Runs over the same visible list as the existing material-group reader.
// Keep metadata here; payloads use its existing 128 KiB array.
struct VertexDemand { u32 pos,bytes,block; };
struct VertexRuns {
    GroupReads::Range ranges[GroupReads::maxItems];
    u32 count;
    bool covers(u32 pos,u32 bytes) const {
        for(u32 i=0;i<count;++i) {
            const GroupReads::Range& r=ranges[i];
            if(r.first>pos)break;
            if(pos<r.end && bytes<=r.end-pos)return true;
        }
        return false;
    }
    bool same(const VertexRuns& other) const {
        if(count!=other.count)return false;
        for(u32 i=0;i<count;++i)
            if(ranges[i].first!=other.ranges[i].first || ranges[i].end!=other.ranges[i].end)return false;
        return true;
    }
    void load(IndexWindowCost& cost) const {
        for(u32 i=0;i<count;++i)cost.demand(ranges[i].first,ranges[i].end-ranges[i].first);
    }
    IndexWindowCost estimate(IndexWindowCost cost,const VertexDemand* draws,u32 n) const {
        load(cost);
        for(u32 i=0;i<n;++i) {
            const VertexDemand& x=draws[i];
            if(!covers(x.pos,x.bytes))cost.demand(x.pos,x.bytes,x.block);
        }
        return cost;
    }
    void collect(const GroupReads& group,u32 gap) {
        count=0;
        u32 used=0;
        for(u32 i=0;i<group.count;) {
            const u32 begin=group.wanted[i].first;
            u32 end=group.wanted[i++].end;
            while(i<group.count) {
                const GroupReads::Range& next=group.wanted[i];
                if(next.first>end && next.first-end>gap)break;
                const u32 last=_max(end,next.end);
                if(last-begin>GroupReads::capacity()-used)break;
                end=last;++i;
            }
            if(end-begin>GroupReads::capacity()-used)continue;
            GroupReads::Range& run=ranges[count++];
            run.first=begin;run.end=end;run.offset=used;used+=end-begin;
        }
    }
};
namespace file_order {
static VertexRuns previous;
static IndexWindowCost base,chosen;
static u32 startCounts[3], attempts, changes, mismatch;
static u64 ordinaryTotals[3], measuredTotals[3];
static bool tracking;
static void select(GroupReads& group,const VertexDemand* draws) {
    if(group.count<2 || !preview_index_groups() || !geometry_vertex_snapshot(stream,&base,startCounts))return;
    GroupTimer timer(groupWork[4]);
    ++attempts;
    previous.count=group.readyCount;
    CopyMemory(previous.ranges,group.ready,previous.count*sizeof(GroupReads::Range));
    IndexWindowCost best=previous.estimate(base,draws,group.count);
    const IndexWindowCost initial=best;
    bool changed=false;
    const VertexRuns* last=&previous;VertexRuns options[2];
    // Small gaps can avoid a second seek when normal reader windows overlap.
    const u32 gaps[]={0,4096,16384,8192,32768};
    const bool batch=preview_batch_reads();
    for(u32 g=0;g<(batch?5u:3u);++g) {
        VertexRuns& candidate=options[g%2];
        candidate.collect(group,gaps[g]);
        // Equal ranges imply identical reads and the same final cursor.
        if(candidate.same(*last) || (g && candidate.same(previous))){last=&candidate;++groupWork[7];continue;}
        last=&candidate;
        ++groupWork[6];
        const IndexWindowCost cost=candidate.estimate(base,draws,group.count);
        if(batch ? !cost.betterBatch(best,initial) :
            (cost.seeks>=best.seeks || cost.reads>best.reads || cost.bytes>best.bytes))continue;
        best=cost;group.readyCount=candidate.count;
        CopyMemory(group.ready,candidate.ranges,candidate.count*sizeof(GroupReads::Range));
        changed=true;
    }
    if(!changed)return;
    ++changes;tracking=true;chosen=base;
    previous.load(base);
    for(u32 i=0;i<group.readyCount;++i)
        chosen.demand(group.ready[i].first,group.ready[i].end-group.ready[i].first);
}
static void demand(u32 pos,u32 size,u32 block,bool hit) {
    if(!tracking)return;
    if(!previous.covers(pos,size))base.demand(pos,size,block);
    if(!hit)chosen.demand(pos,size,block);
}
static void end() {
    if(!tracking)return;
    tracking=false;
    IndexWindowCost state;u32 counts[3];
    if(!geometry_vertex_snapshot(stream,&state,counts)){++mismatch;return;}
    const u32 old[]={base.reads,base.seeks,base.bytes}, expected[]={chosen.reads,chosen.seeks,chosen.bytes};
    for(u32 i=0;i<3;++i){
        const u32 actual=counts[i]-startCounts[i];
        if(expected[i]!=actual)++mismatch;
        ordinaryTotals[i]+=old[i];measuredTotals[i]+=actual;
        if(i==1){groupWork[0]+=old[i];groupWork[1]+=actual;}
        if(i==2){groupWork[8]+=old[i];groupWork[9]+=actual;}
    }
}
static void report() {
    end();
    Msg("R1_VERTEX_ORDER attempts=%u accepted=%u mismatch=%u base_reads=%I64u reads=%I64u base_seeks=%I64u seeks=%I64u base_bytes=%I64u bytes=%I64u",
        attempts,changes,mismatch,ordinaryTotals[0],measuredTotals[0],ordinaryTotals[1],measuredTotals[1],ordinaryTotals[2],measuredTotals[2]);
    attempts=changes=mismatch=0;ZeroMemory(ordinaryTotals,sizeof(ordinaryTotals));ZeroMemory(measuredTotals,sizeof(measuredTotals));
}
}
