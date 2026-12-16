// Optional scratch storage for the vertex demands of one R1 draw group.
// Compiled only within the Xbox vertex residency implementation.
namespace vertex_gap_batch {
extern "C" bool geometry_vertex_gap_enabled();
extern "C" bool geometry_vertex_gap_denied();

enum { capacity=1024*1024, readLimit=128*1024, maxGap=16*1024, reserve=28*1024*1024 };
static BYTE* scratch;
static GeometryReadBatch plan;
static VertexWindowCost observed, stock;
static bool active, stockStaged, acquired;
static u32 tested, chosen, refused, mismatches, hits;
static u64 planningTicks, fetchTicks, stockTotal[3], actualTotal[3];

static bool enabled() { return geometry_vertex_gap_enabled(); }

static bool acquire() {
    if (acquired) return scratch!=NULL;
    acquired=true;
    MEMORYSTATUS mem;
    mem.dwLength=sizeof(mem);
    GlobalMemoryStatus(&mem);
    const u32 available=geometry_vertex_gap_denied() ? 0 : mem.dwAvailPhys;
    if (available>=reserve+capacity)
        scratch=static_cast<BYTE*>(VirtualAlloc(NULL,capacity,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if (!scratch) ++refused;
    Msg("R1_VERTEX_GAP_RESERVE bytes=%u available=%u used_for_guard=%u",
        scratch ? unsigned(capacity) : 0,mem.dwAvailPhys,available);
    return scratch!=NULL;
}

static void close() {
    if (!enabled()) return;
    const bool released=!scratch || VirtualFree(scratch,0,MEM_RELEASE)!=0;
    R_ASSERT2(released,"Vertex group scratch release failed");
    Msg("R1_VERTEX_GAP tested=%u chosen=%u refused=%u mismatch=%u hits=%u released=%u plan_ticks=%I64u fetch_ticks=%I64u stock_reads=%I64u reads=%I64u stock_seeks=%I64u seeks=%I64u stock_bytes=%I64u bytes=%I64u",
        tested,chosen,refused,mismatches,hits,unsigned(released),planningTicks,fetchTicks,
        stockTotal[0],actualTotal[0],stockTotal[1],actualTotal[1],stockTotal[2],actualTotal[2]);
    tested=chosen=refused=mismatches=hits=0;
    planningTicks=fetchTicks=0;
    ZeroMemory(stockTotal,sizeof(stockTotal));
    ZeroMemory(actualTotal,sizeof(actualTotal));
    scratch=NULL;
    active=acquired=false;
}

static bool wins(const VertexWindowCost& candidate,const VertexWindowCost& control) {
    if (candidate.reads>=control.reads || candidate.seeks>control.seeks) return false;
    // Limit extra reads of unrelated bytes to one transfer. Charge at least
    // 16 KiB of extra bytes for each predicted physical read saved.
    if (candidate.bytes<=control.bytes) return true;
    const u32 extra=candidate.bytes-control.bytes;
    return extra<=readLimit && extra<u64(control.reads-candidate.reads)*maxGap;
}

template<class Demand>
static bool start(const Demand* demands,unsigned count,bool useStock,const VertexWindowCost& control,
                  const VertexWindowCost& initial,u32& runs,u32& bytes) {
    if (!enabled() || count<2 || !acquire()) return false;
    C_ASSERT(GeometryReadBatch::maxItems==GroupReads::maxItems);
    const u64 planningBegin=stamp();
    GeometryReadBatch::Request wanted[GeometryReadBatch::maxItems];
    for (unsigned i=0;i<count;++i) {
        wanted[i].first=demands[i].pos;
        wanted[i].length=demands[i].bytes;
    }
    ++tested;
    if (!plan.plan(wanted,count,stream->length(),capacity,maxGap,readLimit)) {
        planningTicks+=stamp()-planningBegin;
        return false;
    }
    observed=initial;
    for (unsigned i=0;i<plan.count;++i)
        observed.demand(plan.ready[i].first,plan.ready[i].length);
    VertexWindowCost proposed=observed;
    for (unsigned i=0;i<count;++i)
        if (!plan.lookup(wanted[i].first,wanted[i].length))
            proposed.demand(wanted[i].first,wanted[i].length);
    const bool useGap=wins(proposed,control);
    planningTicks+=stamp()-planningBegin;
    if (!useGap) return false;

    stock=initial;
    stockStaged=useStock;
    if (useStock)
        for (unsigned i=0;i<group.readyCount;++i)
            stock.demand(group.ready[i].first,group.ready[i].end-group.ready[i].first);
    const u64 fetchBegin=stamp();
    for (unsigned i=0;i<plan.count;++i) {
        const GeometryReadBatch::Range& range=plan.ready[i];
        geometry_seek_vertex_extent(stream,range.first,range.length);
        stream->r(scratch+range.offset,range.length);
    }
    fetchTicks+=stamp()-fetchBegin;
    runs+=plan.count;
    bytes+=plan.used;
    active=true;
    ++chosen;
    return true;
}

static const BYTE* serve(u32 pos,u32 bytes) {
    if (!stockStaged || !group.lookup(pos,bytes)) stock.demand(pos,bytes);
    const GeometryReadBatch::Range* range=plan.lookup(pos,bytes);
    if (range) {
        ++hits;
        return scratch+range->offset+(pos-range->first);
    }
    observed.demand(pos,bytes);
    return NULL;
}

static void finish(const u64* disk,const u64* initial) {
    if (!active) return;
    const u32 prediction[]={observed.reads,observed.seeks,observed.bytes};
    const u32 control[]={stock.reads,stock.seeks,stock.bytes};
    bool mismatch=false;
    for (unsigned i=0;i<3;++i) {
        const u64 delta=disk[i]-initial[i];
        mismatch|=delta!=prediction[i];
        stockTotal[i]+=control[i];
        actualTotal[i]+=delta;
    }
    if (mismatch) ++mismatches;
}
}
