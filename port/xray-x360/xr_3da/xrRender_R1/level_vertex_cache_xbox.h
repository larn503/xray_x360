#pragma once
extern "C" unsigned xr_test_reserve_available(unsigned);
#include "level_vertex_binding_xbox.h"
#include <vectorintrinsics.h>

#include "geometry_frame_probe_xbox.h"
#include "../../xbox360/runtime/session/window_cost.h"
extern "C" void geometry_seek_vertex_extent(CStreamReader*,u32,u32);
extern "C" bool geometry_window_state(CStreamReader*,u32*);
extern "C" void xr_index_group_begin(const R_dsgraph::_NormalItem*,u32);
extern "C" void xr_index_group_end();
#include "../../xbox360/runtime/render/index_window_cost.h"
extern "C" bool geometry_vertex_snapshot(CStreamReader*,IndexWindowCost*,u32*);
extern "C" bool preview_index_groups();
extern "C" bool xr_test_order();
#include "../../xbox360/runtime/render/compact_fetch.h"
#include "../../xbox360/runtime/render/fused.h"
extern "C" bool fused_upload_trial();
extern "C" bool retain_small_reloads();
extern "C" bool short_eviction_trial();
extern "C" bool return_bank_trial();
extern "C" bool ready_extent_trial();
extern "C" bool mixed_turn_trial();
extern "C" unsigned eviction_frame();
namespace vertex_residency {
static SourceLookup<IDirect3DVertexBuffer9*> lookup;
const u32 bankBytes = 2 * 1024 * 1024;
const u32 bankLimit = 16;
const u32 sourceLimit = 128;

#include "../../xbox360/runtime/render/reload_window.h"
static VertexReloadWindow pressure;
static u32 packedUploads,liveRawHits,quietPackedHits;
static ref_declaration checkedDeclarations[sourceLimit];
struct Source {
    __vector4 permutation[2];
    bool vectorLayout,compactLayout;
    mutable bool declarationMatches;
    bool uses_source_layout(u32 id,const ref_declaration& requested) const {
        if(requested==checkedDeclarations[id])return declarationMatches;
        checkedDeclarations[id]=requested;declarationMatches=false;
        if(!requested || requested->dcl_code.size()!=fieldCount+1)return false;
        for(u32 i=0;i<fieldCount;++i){
            D3DVERTEXELEMENT9 expected;
            if(!xr_level_geom_xbox_decl(fields[i],&expected))return false;
            const D3DVERTEXELEMENT9& actual=requested->dcl_code[i];
            if(actual.Stream!=expected.Stream || actual.Offset!=expected.Offset || actual.Type!=expected.Type ||
               actual.Method!=expected.Method || actual.Usage!=expected.Usage || actual.UsageIndex!=expected.UsageIndex)return false;
        }
        return declarationMatches=true;
    }
    IDirect3DVertexBuffer9* identity;
    u32 position, count, stride, fieldCount;
    xr_level_geom_decl fields[MAXD3DDECLLENGTH + 1];
};
static bool keepTail;
static u32 tailDraws,tailWaits;
struct Bank {
    BankTail tail;
    IDirect3DVertexBuffer9* buffer;
    u32 cursor, generation;
    u64 access;
    u32 last_draw_frame;
};
struct Location {
    u32 bank, generation, first, count;
    unsigned long long meshSerial;
    u32 repeatBytes;
    bool prepared;
    unsigned short seenTiles;
    u32 seenFrame,evictedFrame;
    Location* packed; // Node addresses stay valid until entries.clear().
    Location() : bank(0), generation(0), first(0), count(0), meshSerial(0), repeatBytes(0), prepared(false), seenTiles(0), seenFrame(0), evictedFrame(0), packed(NULL) {}
};
// Diagnostic data for the measured turn. No log I/O during a draw.
static Location* slotOwner[8193];
static unsigned promoted,quickMisses;
static void retiredSlot(unsigned slot,u64 serial){
    Location* loc=slotOwner[slot];
    if(loc && loc->meshSerial==serial)loc->evictedFrame=Device.dwFrame;
    slotOwner[slot]=NULL;
}
struct RangeEvent {
    u64 ticks;
    unsigned id,first,vertices,gap,lastDraw,packed,priorPacked;
};
struct TurnSlice {
    unsigned draws[5],bytes[5];
    u64 ticks[5];
    RangeEvent worst[3];
    void add(const RangeEvent& event,unsigned size){
        const unsigned age=event.gap;
        const unsigned group=age==u32(-1)?4:age==0?0:age<=2?1:age<=16?2:3;
        ++draws[group];bytes[group]+=size;ticks[group]+=event.ticks;
        for(unsigned i=0;i<3;++i){
            if(event.ticks<=worst[i].ticks)continue;
            for(unsigned j=2;j>i;--j)worst[j]=worst[j-1];
            worst[i]=event;break;
        }
    }
};
static TurnSlice turnSlice[15];
static void finishRanges(){
    Msg("R1_EVICT_POLICY quick=%u promoted=%u",quickMisses,promoted);
    for(unsigned f=0;f<15;++f){
        TurnSlice& s=turnSlice[f];
        for(unsigned k=0;k<5;++k){
            Msg("R1_EVICT_BIN f=%u bin=%u n=%u bytes=%u ticks=%I64u",228+f,k,s.draws[k],s.bytes[k],s.ticks[k]);
        }
        for(unsigned i=0;i<3 && s.worst[i].ticks;++i){
            const RangeEvent& e=s.worst[i];
            Msg("R1_EVICT_RANGE f=%u id=%u first=%u vertices=%u gap=%u draw_gap=%u packed=%u prior_packed=%u ticks=%I64u",
                228+f,e.id,e.first,e.vertices,e.gap,e.lastDraw,e.packed,e.priorPacked,e.ticks);
        }
    }
    ZeroMemory(slotOwner,sizeof(slotOwner));
    ZeroMemory(turnSlice,sizeof(turnSlice));
    promoted=quickMisses=0;
}

static Source sources[sourceLimit];
const u32 slotLimit=2*bankLimit-1;
static Bank banks[slotLimit];
static xr_cordon_spatial::BankPriority<slotLimit> spatial_priority;
static bool spatial_priority_enabled;
static bool spatial_priority_reclaim;
static unsigned spatial_priority_cold, spatial_priority_forced, spatial_priority_prefetch;
static unsigned spatial_priority_history_saved;
typedef MeshPool<1024> MeshCache;
static MeshCache* meshPool;
static u32 victimDepth;
static ReclaimWindow reclaimWindow;
static TransientRange transient;
static RecentPressure recent;
static u64 reclaimCost[15];
extern "C" void mesh_reclaim_cost(u64* out){CopyMemory(out,reclaimCost,sizeof(reclaimCost));}
static u64 missBytes[4];
static u32 missCount[4],nonOldest;
static u32 meshWaits,admissionMode;
static TurnReserve reserve;
#pragma once
struct ReturnBank {
    enum { threshold=256*1024, minimumFree=84*1024*1024 };
    unsigned lastCheck,granted;
    bool checked;
    bool request(unsigned now,bool mixed){
        if(granted || !mixed || (checked && now-lastCheck<16))return false;
        checked=true;lastCheck=now;return true;
    }
    // One 2 MiB bank leaves at least 82 MiB in this low-memory band.
    static bool fits(unsigned available){return available>=minimumFree;}
};

static ReturnBank returnBank;
#pragma once
// A moving view can expose unseen geometry while still reloading evicted meshes.
struct MixedWindow {
    enum { threshold=256*1024 };
    unsigned frame,fresh,reused;
    bool previous;
    void add(unsigned now,bool first,bool lost,unsigned bytes){
        if(now!=frame){
            previous=now-frame==1 && fresh>=threshold && reused>=threshold;
            frame=now;fresh=reused=0;
        }
        if(first==lost)return;
        unsigned& value=first?fresh:reused;
        const unsigned remaining=threshold-value;
        value+=bytes<remaining?bytes:remaining;
    }
    bool ready(unsigned now) const {
        return frame==now && previous && fresh>=threshold && reused>=threshold;
    }
};

static MixedWindow mixedWindow;
static unsigned mixedGrants,signalFrame,signalFree;
static bool sampledSignal;

static VertexBankLayout layout;
static xr_map<std::pair<u32,u32>, Location> entries;
// Both the source declaration and index buffer stay valid until level unload.
static xr_map<std::pair<SGeometry*,u32>, ref_geom> bindings;
static CStreamReader* stream;
static GroupReads group;
#include "../../xbox360/runtime/render/vertex_window_cost.h"
extern "C" bool geometry_vertex_batch_enabled();
extern "C" bool cordon_mesh_pool_enabled();
extern "C" bool geometry_vertex_eager_snapshot(CStreamReader*,VertexWindowCost*,u64*);
static VertexWindowCost ungroupedVertex;
static u64 groupVertexStart[3],groupVertexDirect[3],groupVertexDisk[3];
static u32 groupVertexTested,groupVertexChosen;
static bool vertexBatchActive;
static u64 stamp();
#include "../../xbox360/runtime/render/vertex_gap_batch.h"

static void finish_vertex_batch() {
    if (!vertexBatchActive) return;
    VertexWindowCost current;
    u64 disk[3];
    if (geometry_vertex_eager_snapshot(stream,&current,disk)) {
        const u32 direct[]={ungroupedVertex.reads,ungroupedVertex.seeks,ungroupedVertex.bytes};
        vertex_gap_batch::finish(disk,groupVertexStart);
        for (unsigned i=0;i<3;++i) {
            groupVertexDirect[i]+=direct[i];
            groupVertexDisk[i]+=disk[i]-groupVertexStart[i];
        }
    }
    vertexBatchActive=false;
    vertex_gap_batch::active=false;
}
#include "../../xbox360/runtime/render/draw_lookup.h"
static bool shortcut;
static DrawLookup<u32,Location> rangesByKey;
static DrawLookup<SGeometry*,ref_geom> bindingsByKey;
#include "../../xbox360/runtime/render/vertex_reads.h"
static const R_dsgraph::_NormalItem* pendingItems;
static u32 pendingCount, skippedGroups, measuredGroups, mismatch;
static bool measuring;
static u32 initial[7];
static WindowCost ordinary,actual;
static u64 ordinaryTotals[3],realTotals[3];
struct DryReader {
    void seek(u32) {}
    void r(void*,u32) {}
};

static u32 fetchedRuns,groupHits,stagedBytes,servedBytes;

static MeshRangeStore smallRanges;
static IDirect3DVertexBuffer9* immutableBuffer;
static u32 immutableBytes,immutableDraws,playImmutableDraws,playUploads;
static u64 playUploadBytes,playStreamBytes;
static u32 count, active, originalBytes, hits, misses, evictions;
static u32 growthLimit = bankLimit;
extern "C" bool geometry_spare_bank_enabled();
extern "C" bool geometry_spare_bank_denied();
static bool spareBankEligible;
static unsigned spareBankResult;
static u64 tick, transferred;
struct UploadCost {
    u64 read, convert, wait, lock, bytes;
};
static UploadCost cost;
struct EarlyCost {u32 calls,bytes;u64 convert,wait,read;};
static EarlyCost earlyCost[52][3];
static u64 sizes[3],bytesBySize[3],timesBySize[3],packedTotal;
static unsigned checkedLayouts;
static u64 stamp() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}
#include "../../xbox360/runtime/session/binding_sample.inc"

extern "C" void preview_vertex_cost(u64* out) {
    out[0]=cost.read; out[1]=cost.convert; out[2]=cost.wait;
    out[3]=cost.lock; out[4]=cost.bytes;
    for(unsigned i=0;i<3;++i){
        out[5+i]=sizes[i];out[8+i]=bytesBySize[i];out[11+i]=timesBySize[i];
    }
    out[14]=packedTotal;
}

// Learn only first-use misses shortly after the loading camera sweep. Keep
// descriptors across level changes, never resources or transformed vertices.
struct Hint { u32 id, first, vertices; };
static Hint hints[512];
static u32 hintCount, hintBytes;
static bool learnNpp2, sawSweep, replayed;
static u32 lastSweepFrame, warmBytes, usedWarmBytes, earlyMissBytes, earlyMisses;

static bool make_permutation(Source& s)
{
    if (s.stride != 32) return false;
    __declspec(align(16)) BYTE order[32];
    for (u32 i = 0; i < 32; ++i) order[i] = BYTE(i % 16);
    for (u32 i = 0; i < s.fieldCount; ++i) {
        const xr_level_geom_decl& f = s.fields[i];
        const u32 width = xr_level_geom_pc_field_size(f.type);
        const u32 unit = (f.type == 6 || f.type == 7) ? 2 : 4;
        for (u32 j = 0; j < width; ++j) {
            const u32 dst = f.offset + j;
            const u32 src = f.offset + (j / unit) * unit + unit - 1 - j % unit;
            if (dst >= 32 || src / 16 != dst / 16) return false;
            order[dst] = BYTE(src % 16);
        }
    }
    s.permutation[0] = __lvx(order,0);
    s.permutation[1] = __lvx(order,16);
    return true;
}

static void close()
{
    if (!stream) return;
    Msg("R1_ADAPTIVE_FETCH reload_bytes=%I64u peak=%u starts=%u stops=%u uploads=%u live_raw=%u quiet_packed=%u",
        pressure.bytes,pressure.peak,pressure.starts,pressure.stops,packedUploads,liveRawHits,quietPackedHits);
    pressure=VertexReloadWindow();
    packedUploads=liveRawHits=quietPackedHits=0;
    Msg("R1_FUSED_UPLOAD proof_mask=%u",checkedLayouts);checkedLayouts=0;
    if(meshPool)Msg("R1_SMALL_RELOAD marked=%u postponed=%u extent_bytes=%u",meshPool->markedReloads,meshPool->postponements,(u32)sizeof(MeshCache::Extent));
    if(meshPool)Msg("R1_RETURN_BANK granted=%u",returnBank.granted);
    if(meshPool)Msg("R1_MIXED_BANK granted=%u",mixedGrants);
    if(meshPool)Msg("R1_MIXED_SIGNAL observed=%u f=%u available=%u",unsigned(sampledSignal),signalFrame,signalFree);
    sampledSignal=false;signalFrame=signalFree=0;
    mixedWindow=MixedWindow();mixedGrants=0;
    returnBank=ReturnBank();
    if(meshPool){
        Msg("R1_READY_EXTENT searches=%u switches=%u",meshPool->searched,meshPool->switched);
        for(unsigned f=0;f<52;++f)for(unsigned k=0;k<3;++k){
            const EarlyCost& v=earlyCost[f][k];
            if(v.calls)Msg("R1_EARLY_COST f=%u k=%u n=%u b=%u c=%I64u w=%I64u r=%I64u",33+f,k,v.calls,v.bytes,v.convert,v.wait,v.read);
        }
        ZeroMemory(earlyCost,sizeof(earlyCost));
        finishRanges();
    }
    compact_fetch::close();
    draw_trace::end();
    bindingSample.enabled=false;
    Msg("R1_MESH_MISSES depth=%u first=%u lost=%u grew_live=%u grew_lost=%u first_b=%I64u lost_b=%I64u grew_live_b=%I64u grew_lost_b=%I64u non_oldest=%u",
        victimDepth,missCount[0],missCount[1],missCount[2],missCount[3],missBytes[0],missBytes[1],missBytes[2],missBytes[3],nonOldest);
    ZeroMemory(missBytes,sizeof(missBytes));ZeroMemory(missCount,sizeof(missCount));nonOldest=0;
    file_order::report();
    finish_vertex_batch();
    vertex_gap_batch::close();
    if (geometry_vertex_batch_enabled()) {
        Msg("R1_ALIFE_VERTEX_BATCH tested=%u chosen=%u direct_reads=%I64u disk_reads=%I64u direct_seeks=%I64u disk_seeks=%I64u direct_bytes=%I64u disk_bytes=%I64u",
            groupVertexTested,groupVertexChosen,groupVertexDirect[0],groupVertexDisk[0],
            groupVertexDirect[1],groupVertexDisk[1],groupVertexDirect[2],groupVertexDisk[2]);
        groupVertexTested=groupVertexChosen=0;
        ZeroMemory(groupVertexDirect,sizeof(groupVertexDirect));
        ZeroMemory(groupVertexDisk,sizeof(groupVertexDisk));
    }
    Msg("R1_GROUP_COMPARE groups=%u skipped=%u mismatch=%u old_fills=%I64u fills=%I64u old_seeks=%I64u seeks=%I64u old_bytes=%I64u bytes=%I64u",
        measuredGroups,skippedGroups,mismatch,ordinaryTotals[0],realTotals[0],ordinaryTotals[1],realTotals[1],ordinaryTotals[2],realTotals[2]);
    skippedGroups=measuredGroups=mismatch=0;
    ZeroMemory(ordinaryTotals,sizeof(ordinaryTotals));ZeroMemory(realTotals,sizeof(realTotals));
    pendingItems=NULL;measuring=false;
    Msg("R1_GROUP_READS enabled=%u runs=%u hits=%u fetched=%u served=%u",preview_group_reads(),fetchedRuns,groupHits,stagedBytes,servedBytes);
    group.reset(); fetchedRuns=groupHits=stagedBytes=servedBytes=0;
    Msg("R1_TURN_RESERVE enabled=%u base=%u added=%u refused=%u failed=%u banks=%u",reserve.enabled,layout.slots,reserve.added,reserve.refused,reserve.failed,active);
    if(meshPool)Msg("R1_MESH_DESCRIPTORS tile=%u bytes=%u nodes=%u ceiling=8192 whole=%u grants=%I64u align=%I64u tail=%I64u",
        meshPool->Tile,(u32)sizeof(*meshPool),meshPool->highWater,meshPool->wholeGrants,meshPool->grants,meshPool->alignmentWaste,meshPool->tailWaste);
    Msg("R1_MESH_POOL active=%u metadata=%u waits=%u",meshPool!=NULL,meshPool?(u32)sizeof(MeshCache):0,meshWaits);
    Msg("R1_ADMISSION mode=%u cold=%u triggers=%u",admissionMode,meshPool?meshPool->coldDraws:0,meshPool?meshPool->triggers:0);
    meshWaits=0;
    if(meshPool){
        BOOL released=VirtualFree(meshPool,0,MEM_RELEASE);
        R_ASSERT2(released,"Failed to release mesh placement metadata");
        meshPool=NULL;
    }
    Msg("R1_SOURCE_LOOKUP kind=vertex mode=%u calls=%u scans=%u comparisons=%u",lookup.enabled,lookup.calls,lookup.scans,lookup.comparisons);
    lookup.begin(false);
    Msg("R1_VERTEX_RESIDENCY original=%u allocated=%u banks=%u placeholders=%u hits=%u misses=%u evictions=%u read_bytes=%I64u",
        originalBytes, layout.allocated(active), active, count, hits, misses, evictions, transferred);
    Msg("R1_BANK_LAYOUT small=%u slots=%u active=%u backing=%u",layout.smallBytes,layout.slots,active,layout.allocated(active));
    if (learnNpp2)
        Msg("R1_VERTEX_WARM sweep=%u uploaded=%u used=%u early_misses=%u early_bytes=%u next_ranges=%u next_bytes=%u",
            sawSweep, warmBytes, usedWarmBytes, earlyMisses, earlyMissBytes, hintCount, hintBytes);
    learnNpp2 = sawSweep = replayed = false;
    lastSweepFrame = warmBytes = usedWarmBytes = earlyMissBytes = earlyMisses = 0;
    xr_level_vertices_xbox.source_bytes = 0;
    xr_level_vertices_xbox.resolve = 0;
    RCache.set_Vertices(NULL, 0);
    Msg("R1_DRAW_LOOKUP enabled=%u bytes=%u range_calls=%u range_hits=%u bind_calls=%u bind_hits=%u",
        shortcut,sizeof(rangesByKey)+sizeof(bindingsByKey),rangesByKey.calls,rangesByKey.hits,bindingsByKey.calls,bindingsByKey.hits);
    rangesByKey.clear();bindingsByKey.clear();
    bindings.clear();
    u32 topBytes=0,topSource=0,topFirst=0; u64 repeated=0;
    for(xr_map<std::pair<u32,u32>,Location>::const_iterator it=entries.begin();it!=entries.end();++it){
        const u32 bytes=it->second.repeatBytes; repeated+=bytes;
        if(bytes>topBytes){topBytes=bytes;topSource=it->first.first;topFirst=it->first.second;}
    }
    Msg("R1_BANK_TAIL mode=%u draws=%u waits=%u repeat=%I64u top_source=%u top_first=%u top_bytes=%u",keepTail,tailDraws,tailWaits,repeated,topSource,topFirst,topBytes);
    Msg("R1_TREE_INDEX_SPAN mode=%u calls=%u shorter=%u full=%I64u requested=%I64u",prefixEnabled,prefixCalls,shortCalls,prefixFull,prefixRequested);
    prefixFull=prefixRequested=0;
    prefixCalls=shortCalls=0;
    tailDraws=tailWaits=0;
    entries.clear();
    for (u32 i = 0; i < active; ++i) {
        banks[i].buffer->BlockUntilNotBusy();
        banks[i].buffer->Release();
    }
    if (spareBankEligible) Msg("R1_SPARE_BANK_CLOSE outcome=%u bytes=%u",
        spareBankResult,spareBankResult==1 ? layout.capacity(layout.slots) : 0);
    spareBankEligible=false;
    spareBankResult=0;
    ZeroMemory(banks, sizeof(banks));
    for(u32 i=0;i<count;++i)checkedDeclarations[i]=ref_declaration();
    ZeroMemory(sources, sizeof(sources));
    Msg("R1_DIRECT_VERTICES bytes=%u draws=%u play_draws=%u play_uploads=%u play_bytes=%I64u play_stream_bytes=%I64u",
        immutableBytes,immutableDraws,playImmutableDraws,playUploads,playUploadBytes,playStreamBytes);
    if(immutableBuffer){immutableBuffer->BlockUntilNotBusy();immutableBuffer->Release();immutableBuffer=NULL;}
    immutableBytes=immutableDraws=playImmutableDraws=playUploads=0;
    playUploadBytes=playStreamBytes=0;
    smallRanges.reset("vertices");
    stream->close();
    stream = 0;
    count = active = originalBytes = hits = misses = evictions = 0;
    growthLimit = bankLimit;
    tick = transferred = 0;
}

static bool remember(CStreamReader& input, u32 vertices, u32 stride,
    const xr_level_geom_decl* fields, u32 fieldCount, IDirect3DVertexBuffer9** identity)
{
    if (count >= sourceLimit || !fieldCount || fieldCount > MAXD3DDECLLENGTH ||
        !stride || !vertices || vertices > input.elapsed() / stride)
        return false;
    // Existing visuals share geometry identities. Only the draw binds the backing bank.
    if (FAILED(HW.pDevice->CreateVertexBuffer(stride, D3DUSAGE_WRITEONLY, 0,
            D3DPOOL_MANAGED, identity, 0)))
        return false;
    Source& source = sources[count++];
    source.identity = *identity;
    source.position = input.tell();
    source.count = vertices;
    source.stride = stride;
    source.fieldCount = fieldCount;
    CopyMemory(source.fields, fields, fieldCount * sizeof(*fields));
    source.vectorLayout = make_permutation(source);
    source.compactLayout=source.vectorLayout && compact_fetch::layout(fields,fieldCount,stride);
    originalBytes += vertices * stride;
    input.advance(vertices * stride);
    return true;
}

static u32 find(IDirect3DVertexBuffer9* identity)
{
    return lookup.find(sources,count,identity);
}

static void try_spare_bank() {
    if (!spareBankEligible || spareBankResult || Device.dwPrecacheFrame ||
        active!=layout.slots || active>=slotLimit) return;

    const u32 bytes=layout.capacity(active);
    MEMORYSTATUS memory;
    memory.dwLength=sizeof(memory);
    GlobalMemoryStatus(&memory);
    const u32 available=geometry_spare_bank_denied() ? 0 : memory.dwAvailPhys;
    const u32 reserve=24*1024*1024;
    if (available<reserve+bytes) {
        spareBankResult=2;
    } else {
        const HRESULT result=HW.pDevice->CreateVertexBuffer(bytes,D3DUSAGE_WRITEONLY,0,
            D3DPOOL_MANAGED,&banks[active].buffer,0);
        spareBankResult=SUCCEEDED(result) ? 1 : 3;
        if (spareBankResult==1) ++active;
    }
    Msg("R1_SPARE_BANK outcome=%u free=%u checked=%u requested=%u reserve=%u",
        spareBankResult,memory.dwAvailPhys,available,bytes,reserve);
}

static u32 spatial_demand_slot()
{
    return growthLimit ? growthLimit - 1 : 0;
}

static bool reserve_range(u32 bytes, u32 stride, u32& index, u32& offset, bool recycle=true, bool inner=false)
{
    for (index = 0; index < active; ++index) {
        offset = ((banks[index].cursor + stride - 1) / stride) * stride;
        if ((recycle || index < spatial_demand_slot()) && offset + bytes <= layout.capacity(index))
            return true;
    }
    if (active < (recycle ? growthLimit : spatial_demand_slot()) && bytes <= layout.capacity(active)) {
        HRESULT result = HW.pDevice->CreateVertexBuffer(layout.capacity(index), D3DUSAGE_WRITEONLY,
            0, D3DPOOL_MANAGED, &banks[index].buffer, 0);
        if (SUCCEEDED(result)) {
            ++active;
        } else {
            growthLimit = active;
            Msg("R1_VERTEX_RESIDENCY_GROWTH_LIMIT banks=%u hr=%08x", active, (u32)result);
        }
    }
    if (index == active && !recycle) {
        if (!inner || !spatial_priority_enabled || !spatial_priority_reclaim)
            return false;
        for (u32 slot = 0; slot < active; ++slot) {
            if (slot < spatial_demand_slot() && bytes <= layout.capacity(slot) &&
                !spatial_priority.held(slot, banks[slot].generation) &&
                xr_cordon_spatial::draw_has_cooled(Device.dwFrame, banks[slot].last_draw_frame) &&
                !banks[slot].buffer->IsBusy() &&
                (index == active || spatial_priority.prefer(banks, slot, index)))
                index = slot;
        }
        if (index == active)
            return false;
        spatial_priority_reclaim = false;
        ++spatial_priority_prefetch;
        ++evictions;
    }
    if (index == active) try_spare_bank();
    if (index == active) {
        if (!active) return false;
        index = layout.victim(banks,active,bytes);
        if (spatial_priority_enabled) {
            u32 cold = active;
            for (u32 slot = 0; slot < active; ++slot) {
                if (bytes <= layout.capacity(slot) && (slot == spatial_demand_slot() ||
                    !spatial_priority.held(slot, banks[slot].generation)) &&
                    (cold == active || spatial_priority.prefer(banks, slot, cold)))
                    cold = slot;
            }
            if (cold < active && (cold == index ||
                xr_cordon_spatial::draw_has_cooled(Device.dwFrame, banks[cold].last_draw_frame))) {
                index = cold;
                ++spatial_priority_cold;
            } else {
                ++spatial_priority_forced;
                // All ordinary victims may hold current-zone geometry.
                // Prefer a cooled bank without a recent near-player visit.
                if (spatial_priority.recent(index, banks[index].generation)) {
                    u32 other = active;
                    for (u32 slot = 0; slot < active; ++slot)
                        if (bytes <= layout.capacity(slot) && !spatial_priority.recent(slot, banks[slot].generation) &&
                            xr_cordon_spatial::draw_has_cooled(Device.dwFrame, banks[slot].last_draw_frame) &&
                            !banks[slot].buffer->IsBusy() && (other == active || banks[slot].access < banks[other].access))
                            other = slot;
                    if (other < active) {
                        index = other;
                        ++spatial_priority_history_saved;
                    }
                }
            }
        }
        // All earlier draws from this bank must finish before overwriting any bytes.
        const u64 begin=stamp();
        banks[index].buffer->BlockUntilNotBusy();
        cost.wait+=stamp()-begin;
        ++evictions;
    }
    banks[index].tail.reset();
    ++banks[index].generation;
    banks[index].cursor = offset = 0;
    return true;
}

static unsigned source_bytes(IDirect3DVertexBuffer9* identity, unsigned actual)
{
    const u32 id = find(identity);
    return id == count ? actual : sources[id].count * sources[id].stride;
}

static bool write_vertices(const Source& source,u32 pos,u32 vertices,BYTE* dest,const BYTE* cached,bool compact=false)
{
    const u32 stride=source.stride;
    if (!compact && prepared_geometry::ready() && prepared_geometry::read(prepared_geometry::vertices,
        u32(&source-sources), (pos-source.position)/stride, vertices, dest))
        return true;
    using namespace xr_geometry_frame_probe;
    const u64 seekStart=clock_if_enabled();

    const u64 seekBegin=stamp();
    if(!cached) geometry_seek_vertex_extent(stream,pos,vertices*stride);
    cost.read+=stamp()-seekBegin;
    if (seekStart) current.vertexRead+=clock_if_enabled()-seekStart;
    // Convert in cached CPU memory. The GPU allocation receives sequential writes.
    __declspec(align(128)) static BYTE staging[32 * 1024];
    const u32 batch = sizeof(staging) / stride;
    const bool fused=compact && fused_upload_trial();
    const bool color=compact && source.fields[4].type==4;
    bool converted = batch != 0;
    for (u32 done = 0; converted && done < vertices;) {
        const u32 n = vertices - done < batch ? vertices - done : batch;
        const u32 length = n * stride;
        const u64 readStart=clock_if_enabled();
        const u64 readBegin=stamp();
        if(cached) CopyMemory(staging,cached+done*stride,length);
        else stream->r(staging,length);
        const u64 convertBegin=stamp();
        cost.read+=convertBegin-readBegin;
        if (readStart) current.vertexRead+=clock_if_enabled()-readStart;
        if(fused){
            DWORD* out=(DWORD*)(dest+done*28);
            const unsigned kind=source.fieldCount==5?0:color?2:1;
            if(!(checkedLayouts&(1u<<kind))){
                // Compare actual file data on the PPC using cached memory.
                __declspec(align(16)) DWORD reference[8],candidate[7],packed[7];
                for(unsigned k=0;k<2;++k){
                    __vector4 lane=__lvx(staging,k*16);
                    __stvx(__vperm(lane,lane,source.permutation[k]),reference,k*16);
                }
                compact_fetch::copy28(packed,reference,1);
                compact_fetch::from_le28(candidate,staging,1,color);
                if(memcmp(candidate,packed,sizeof(packed)))return false;
                checkedLayouts|=1u<<kind;
            }
            compact_fetch::from_le28(out,staging,n,color);
        }else if (source.vectorLayout && (compact || !(reinterpret_cast<ULONG_PTR>(dest) & 15))) {
            BYTE* target = compact ? staging : dest + done * stride;
            for (u32 j = 0; j < length; j += 32) {
                const __vector4 a = __lvx(staging, j);
                const __vector4 b = __lvx(staging, j + 16);
                __stvx(__vperm(a, a, source.permutation[0]), target, j);
                __stvx(__vperm(b, b, source.permutation[1]), target, j + 16);
            }
            if(compact)compact_fetch::copy28((DWORD*)(dest+done*28),(const DWORD*)staging,n);
        } else {
            converted = xr_level_geom_xbox_convert_payload_le(staging, length, n,
                stride, source.fields, source.fieldCount);
            if (converted) CopyMemory(dest + done * stride, staging, length);
        }
        const u64 ticks=stamp()-convertBegin;
        const unsigned bin=length<=1024?0:length<=8192?1:2;
        ++sizes[bin];bytesBySize[bin]+=length;timesBySize[bin]+=ticks;
        if(compact)packedTotal+=length;
        cost.convert+=ticks;
        cost.bytes+=length;
        done += n;
    }
    return converted;
}

// Each retained interval must lie inside a single declaration and start at a legal
// base vertex. Other layouts keep the validated CPU path and the same byte budget.
static const Source* span_source(u32 pos,u32 bytes,u32 packed) {
    for(u32 i=0;i<count;++i){
        const Source& s=sources[i];
        if(pos<s.position) continue;
        const u32 delta=pos-s.position,extent=s.count*s.stride;
        if(delta<=extent && bytes<=extent-delta && !(delta%s.stride) &&
            !(bytes%s.stride) && !(packed%s.stride)) return &s;
    }
    return NULL;
}
static void build_ranges(CStreamReader& input,u32 budget,bool direct) {
    const u32 size=smallRanges.plan(budget);
    if(!size)return;
    if(direct){
        IDirect3DVertexBuffer9* buf=NULL;
        HRESULT hr=HW.pDevice->CreateVertexBuffer(size,D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&buf,0);
        if(SUCCEEDED(hr)){
            BYTE* dest=NULL;
            hr=buf->Lock(0,0,(void**)&dest,0);
            if(SUCCEEDED(hr)){
                const u32 saved=input.tell();
                bool valid=true;
                for(u32 i=0;i<smallRanges.span_count() && valid;++i){
                    u32 pos,bytes,packed;smallRanges.span(i,pos,bytes,packed);
                    const Source* s=span_source(pos,bytes,packed);
                    valid=s && write_vertices(*s,pos,bytes/s->stride,dest+packed,NULL);
                }
                input.seek(saved);
                hr=buf->Unlock();
                if(valid && SUCCEEDED(hr)){immutableBuffer=buf;immutableBytes=size;return;}
            }
            buf->Release();
        }
        Msg("R1_DIRECT_VERTEX_FALLBACK bytes=%u hr=%08x",size,(u32)hr);
    }
    smallRanges.build_cpu(input);
}
static bool upload(const Source& source, u32 first, u32 vertices, u32 index, u32 offset, Location& location,bool compact=false)
{
    Bank& bank = banks[index];
    const u32 stride = source.stride, bytes = vertices * stride;
    BYTE* dest = 0;
    if(keepTail && bank.tail.claim(offset+bytes)){
        const u64 begin=stamp();
        bank.buffer->BlockUntilNotBusy();
        cost.wait+=stamp()-begin; ++tailWaits;
    }
    const u64 lockBegin=stamp();
    if (FAILED(bank.buffer->Lock(0, 0, (void**)&dest, D3DLOCK_NOOVERWRITE)))
        return false;
    cost.lock+=stamp()-lockBegin;
    const u32 pos=source.position+first*stride;
    const BYTE* cached=smallRanges.lookup(pos,bytes);
    const bool fromFile=cached==NULL;
    if (fromFile && vertexBatchActive) ungroupedVertex.demand(pos,bytes);
    if (!cached && measuring) ordinary.demand(pos,bytes,32768/stride*stride);
    if (!cached) {
        cached=vertex_gap_batch::active ? vertex_gap_batch::serve(pos,bytes) : group.lookup(pos,bytes);
        if (cached) { ++groupHits; servedBytes+=bytes; }
    }
    if (fromFile)file_order::demand(pos,bytes,32768/stride*stride,cached!=NULL);
    if (!cached && measuring) actual.demand(pos,bytes,32768/stride*stride);
    const bool converted=write_vertices(source,pos,vertices,dest+offset,cached,compact);
    if(!Device.dwPrecacheFrame){
        ++playUploads;playUploadBytes+=bytes;
        if(location.count) location.repeatBytes+=bytes;
        if(!cached)playStreamBytes+=bytes;
    }
    const u64 unlockBegin=stamp();
    const HRESULT unlocked = bank.buffer->Unlock();
    cost.lock+=stamp()-unlockBegin;
    if (!converted || FAILED(unlocked)) return false;
    const u32 gpuStride=compact?28:stride;
    bank.cursor = offset + gpuStride*vertices;
    if(compact)compact_fetch::reducedBytes+=4*vertices;
    location.prepared = false;
    location.bank = index;
    location.generation = bank.generation;
    location.first = offset / gpuStride;
    location.count = vertices;
    return true;
}

static bool mesh_upload(const Source& source,u32 first,u32 vertices,Location& loc,bool warm,bool compact=false) {
    const u32 stride=compact?28:source.stride,bytes=vertices*stride;
    u32 offset=0;
    const bool playing=!warm && !Device.dwPrecacheFrame;
    if(playing && loc.seenTiles && Device.dwFrame-loc.seenFrame==1)recent.miss(bytes);
    const bool early=victimDepth==3406 && playing && (recent.bytes>=512*1024 && recent.previousBytes>=1024*1024);
    const bool lost=loc.count && !meshPool->resident(loc.generation,loc.meshSerial);
    const bool policy=victimDepth && reclaimWindow.active(Device.dwFrame,!warm && !Device.dwPrecacheFrame,lost,bytes,growthLimit,128*1024);
    u32 slot=meshPool->find(bytes,stride,offset);
    if(warm && (!slot || meshPool->unsafe(slot)))return false;
    if (!warm && !Device.dwPrecacheFrame && loc.count && reserve.enabled)
        reserve.miss(Device.dwFrame,bytes);
    if (!slot && active==growthLimit && growthLimit==layout.slots+reserve.added &&
        active<(reserve.expanded ? unsigned(MeshCache::maxBanks) : 18u) && !warm && !Device.dwPrecacheFrame) {
        const bool regular=reserve.ask(Device.dwFrame,layout.slots);
        const bool mixed=mixed_turn_trial() && mixedWindow.ready(Device.dwFrame);
        const bool alternate=reserve.enabled && reserve.expanded && !reserve.failed && !reserve.added &&
            return_bank_trial() && returnBank.request(Device.dwFrame,mixed);
        if(regular || alternate){
        MEMORYSTATUS mem;
        mem.dwLength=sizeof(mem);GlobalMemoryStatus(&mem);
        const u32 available=xr_test_reserve_available(mem.dwAvailPhys);
        const bool fitsNormal=reserve.fits(available);
        const bool useAlternate=alternate && !fitsNormal && ReturnBank::fits(available);
        if ((regular && fitsNormal) || useAlternate) {
            const HRESULT hr=HW.pDevice->CreateVertexBuffer(bankBytes,D3DUSAGE_WRITEONLY,0,D3DPOOL_MANAGED,&banks[active].buffer,0);
            if (SUCCEEDED(hr)) {
                if(reserve.expanded)Msg("R1_PRESSURE_GROW frame=%u banks=%u before=%u demand=%u prior=%u",
                    Device.dwFrame,active+1,mem.dwAvailPhys,reserve.current,reserve.previous);
                ++active;++growthLimit;++reserve.added;reserve.memoryDenied=useAlternate;meshPool->grow();
                if(useAlternate){++mixedGrants; ++returnBank.granted;reserve.attempted=true;reserve.attemptFrame=Device.dwFrame;}
                slot=meshPool->find(bytes,stride,offset);
            } else ++reserve.failed;
        } else if(regular){++reserve.refused;reserve.memoryDenied=true;}
        }
    }
    if(!slot && active<growthLimit){
        const HRESULT hr=HW.pDevice->CreateVertexBuffer(bankBytes,D3DUSAGE_WRITEONLY,
            0,D3DPOOL_MANAGED,&banks[active].buffer,0);
        if(SUCCEEDED(hr)){
            ++active;meshPool->grow();
            slot=meshPool->find(bytes,stride,offset);
        }else{
            growthLimit=active;
            Msg("R1_VERTEX_RESIDENCY_GROWTH_LIMIT banks=%u hr=%08x",active,(u32)hr);
        }
    }
    if(!slot && meshPool->oldest) {
        const u64 begin=stamp();
        u32 removed=0,diverted=0;
        do {
            if(retain_small_reloads())meshPool->deferSmallReloads();
            if(early) {
                const u32 n=recent.reclaim(*meshPool,bytes,stride,diverted);
                ++reclaimCost[13];reclaimCost[14]+=n;removed+=n;
            } else if(policy && victimDepth>=1500 && reclaimWindow.repeatBytes>=growthLimit*(256*1024)) {
                const u32 batch=reclaimWindow.repeatBytes>=growthLimit*(512*1024) ? 256*1024 : 64*1024;
                const u32 n=transient.release(*meshPool,Device.dwFrame,bytes,stride,2,diverted,batch);
                ++reclaimCost[8];reclaimCost[9]+=n;
                if(n)removed+=n;
                else removed+=meshPool->reclaim(bytes,stride,4,diverted);
            } else if(policy)removed+=meshPool->reclaim(bytes,stride,4,diverted);
            else {meshPool->retire(meshPool->oldest);++removed;}
            slot=meshPool->find(bytes,stride,offset);
        } while(!slot && meshPool->oldest);
        evictions+=removed;nonOldest+=diverted;
        reclaimCost[0]+=stamp()-begin;++reclaimCost[1];reclaimCost[2]+=removed;reclaimCost[3]+=diverted;
    }
    if(!slot)return false;
    if(playing && ready_extent_trial())slot=meshPool->readyAlternative(slot,bytes,stride,offset);
    meshPool->onRetire=retiredSlot;
    const MeshCache::Grant g=meshPool->claim(slot,offset,bytes);
    const bool mark=playing && lost && vertices*source.stride<=8192 && retain_small_reloads();
    meshPool->nodes[g.slot].secondChance=mark?1:0;
    if(mark)++meshPool->markedReloads;
    if(g.wait){
        const u64 begin=stamp();
        banks[g.bank].buffer->BlockUntilNotBusy();
        cost.wait+=stamp()-begin;
        meshPool->finishedWait(g.bank);
        ++meshWaits;
    }
    if(!upload(source,first,vertices,g.bank,g.offset,loc,compact))return false;
    loc.meshSerial=g.serial;loc.generation=g.slot;loc.evictedFrame=0;
    slotOwner[g.slot]=&loc;
    return true;
}

static bool resident(const Location& loc, u32 vertices)
{
    return loc.count>=vertices && (loc.bank==slotLimit ||
        (loc.bank<active && loc.generation==banks[loc.bank].generation));
}

static bool use_resident(Location& loc,const Source& source,u32 first,u32 vertices) {
    if(meshPool && loc.bank!=slotLimit){
        if(loc.count>=vertices && loc.bank<active && meshPool->resident(loc.generation,loc.meshSerial))
            return true;
    }else if(resident(loc,vertices))return true;
    if(keepTail && loc.count>=vertices && loc.bank<active &&
       banks[loc.bank].tail.contains(banks[loc.bank].generation,loc.generation,loc.first*source.stride))return true;
    if(!immutableBuffer)return false;
    u32 at=0;
    if(!smallRanges.offset(source.position+first*source.stride,vertices*source.stride,at))return false;
    loc.bank=slotLimit;loc.first=at/source.stride;loc.count=vertices;loc.prepared=false;
    return true;
}

extern "C" void xr_group_clear() {
    xr_index_group_end();
    file_order::end();
    finish_vertex_batch();
    if (measuring) {
        u32 end[7];
        if (!geometry_window_state(stream,end)) { ++mismatch; measuring=false; pendingItems=NULL; group.reset(); return; }
        const u32 delta[]={end[4]-initial[4],end[5]-initial[5],end[6]-initial[6]};
        if (delta[0]!=actual.fills || delta[1]!=actual.seeks || delta[2]!=actual.bytes) ++mismatch;
        ordinaryTotals[0]+=ordinary.fills; ordinaryTotals[1]+=ordinary.seeks; ordinaryTotals[2]+=ordinary.bytes;
        for(u32 i=0;i<3;++i) realTotals[i]+=delta[i];
        measuring=false;
    }
    pendingItems=NULL;group.reset();
}
extern "C" void xr_group_prepare(const R_dsgraph::_NormalItem* items,u32 n) {
    if (prepared_geometry::ready())
        return;
    xr_index_group_begin(items,n);
    pendingItems=items; pendingCount=n;
}
static bool compatible(u32 id,const Source& source,SGeometry* geometry) {
    return source.compactLayout && source.uses_source_layout(id,geometry->dcl) &&
        compact_fetch::verify(RCache.programmable_vs_xbox());
}
static void plan_on_miss(u32 requestedId,u32 requestedFirst) {
    const R_dsgraph::_NormalItem* items=pendingItems;
    const u32 n=pendingCount;
    pendingItems=NULL;
    if (n<2 || !stream || !geometry_window_state(stream,initial)) return;
    const bool ordinaryBanks=(!meshPool || cordon_mesh_pool_enabled()) && geometry_vertex_batch_enabled() && !Device.dwPrecacheFrame;
    if (!meshPool && !ordinaryBanks) return;
    typedef VertexDemand Demand;
    bool reached=!preview_batch_reads();
    Demand demands[GroupReads::maxItems];
    WindowCost start={initial[0],initial[1],initial[2],stream->length(),0,0,0,initial[3]!=0};
    WindowCost normal=start,planned=start;
    for (u32 i=0;i<n;++i) {
        IRender_Visual* v=items[i].pVisual;
        IRender_Mesh* mesh=NULL;
        if (v->Type==MT_NORMAL || (preview_batch_reads() && v->Type==MT_PROGRESSIVE)) mesh=static_cast<Fvisual*>(v);
        else if (v->Type==MT_TREE_ST || v->Type==MT_TREE_PM) mesh=static_cast<FTreeVisual*>(v);
        if (!mesh || !mesh->rm_geom) continue;
        SGeometry* geom=&*mesh->rm_geom;
        const u32 id=find(geom->vb);
        if (id==count) continue;
        const Source& s=sources[id];
        const u32 first=mesh->vBase, vertices=mesh->vCount;
        if (!reached && id==requestedId && first==requestedFirst)reached=true;
        if (!reached || geom->vb_stride!=s.stride || first>s.count || vertices>s.count-first ||
            !vertices || vertices>GroupReads::capacity()/s.stride) continue;
        xr_map<std::pair<u32,u32>,Location>::const_iterator old=entries.find(std::make_pair(id,first));
        Location loc;
        if (old!=entries.end()) loc=old->second;
        if (!use_resident(loc,s,first,vertices) &&
            !(loc.packed && use_resident(*loc.packed,s,first,vertices) && compatible(id,s,geom))) {
            if (group.count==GroupReads::maxItems) break;
            Demand& x=demands[group.count];
            x.pos=s.position+first*s.stride; x.bytes=vertices*s.stride; x.block=32768/s.stride*s.stride;
            group.add(x.pos,x.bytes);
            normal.demand(x.pos,x.bytes,x.block);
        }
    }
    DryReader dry;
    group.fetch(dry);
    if (ordinaryBanks) {
        if ((!group.readyCount && (!vertex_gap_batch::enabled() || group.count<2)) ||
            !geometry_vertex_eager_snapshot(stream,&ungroupedVertex,groupVertexStart)) {
            group.readyCount=0;
            return;
        }
        VertexWindowCost direct=ungroupedVertex,batched=ungroupedVertex;
        for (u32 j=0;j<group.readyCount;++j) {
            const GroupReads::Range& r=group.ready[j];
            batched.demand(r.first,r.end-r.first);
        }
        for (u32 k=0;k<group.count;++k) {
            const Demand& x=demands[k];
            direct.demand(x.pos,x.bytes);
            if (!group.lookup(x.pos,x.bytes)) batched.demand(x.pos,x.bytes);
        }
        ++groupVertexTested;
        const bool useStock=batched.improves(direct);
        if (vertex_gap_batch::start(demands,group.count,useStock,useStock?batched:direct,
                                   ungroupedVertex,fetchedRuns,stagedBytes)) {
            vertexBatchActive=true;
            ++groupVertexChosen;
            return;
        }
        if (!useStock) { group.readyCount=0; return; }
        vertexBatchActive=true;
        ++groupVertexChosen;
        for (u32 j=0;j<group.readyCount;++j) {
            const GroupReads::Range& r=group.ready[j];
            geometry_seek_vertex_extent(stream,r.first,r.end-r.first);
            stream->r(group.bytes+r.offset,r.end-r.first);
            stagedBytes+=r.end-r.first;
        }
        fetchedRuns+=group.readyCount;
        return;
    }
    if (!group.readyCount && (!preview_index_groups() || group.count<2)) return;
    for (u32 j=0;j<group.readyCount;++j) {
        const GroupReads::Range& r=group.ready[j];
        planned.demand(r.first,r.end-r.first,32768);
    }
    for (u32 k=0;k<group.count;++k) {
        const Demand& x=demands[k];
        if (!group.lookup(x.pos,x.bytes)) planned.demand(x.pos,x.bytes,x.block);
    }
    if (planned.fills>normal.fills || planned.seeks>normal.seeks ||
        (planned.fills==normal.fills && planned.seeks==normal.seeks) ||
        planned.bytes>normal.bytes+4096) {
        ++skippedGroups;group.readyCount=0;
    }
    file_order::select(group,demands);
    if(!group.readyCount)return;
    ordinary=actual=start;measuring=true;++measuredGroups;
    for (u32 j=0;j<group.readyCount;++j) {
        const GroupReads::Range& r=group.ready[j];
        actual.demand(r.first,r.end-r.first,32768);
        stream->seek(r.first);stream->r(group.bytes+r.offset,r.end-r.first);
    }
    fetchedRuns+=group.readyCount;
    for (u32 j=0;j<group.readyCount;++j) stagedBytes+=group.ready[j].end-group.ready[j].first;
}

static void warm_previous_visit()
{
    // Only append into existing banks. A prediction never grows the pool,
    // evicts a visible range, or waits for an in-flight bank to be recycled.
    for (u32 h = 0; h < hintCount; ++h) {
        const Hint& v = hints[h];
        if (v.id >= count) continue;
        const Source& s = sources[v.id];
        if (!v.vertices || v.first > s.count || v.vertices > s.count - v.first) continue;
        Location& loc = entries[std::make_pair(v.id, v.first)];
        if (use_resident(loc,s,v.first,v.vertices)) {
            draw_trace::add(2,v.id,v.first,v.vertices,s.stride,false,loc.bank,loc.first*s.stride);
            continue;
        }
        const u32 bytes = v.vertices * s.stride;
        if(meshPool){
            if(mesh_upload(s,v.first,v.vertices,loc,true)){
                draw_trace::add(2,v.id,v.first,v.vertices,s.stride,true,loc.bank,loc.first*s.stride);
                warmBytes+=bytes;
                loc.prepared=true;
            } else draw_trace::add(3,v.id,v.first,v.vertices,s.stride,true,0,0);
            continue;
        }
        for (u32 i = 0; i < active; ++i) {
            const u32 offset = ((banks[i].cursor + s.stride - 1) / s.stride) * s.stride;
            if (offset <= layout.capacity(i) && bytes <= layout.capacity(i) - offset) {
                if (upload(s,v.first,v.vertices,i,offset,loc)) {
                    warmBytes += bytes;
                    loc.prepared = true;
                }
                break;
            }
        }
    }
    hintCount = hintBytes = 0;
}

static bool resolve(SGeometry* geometry, u32 first, u32 vertices, u32& base, SGeometry*& binding,
    IDirect3DIndexBuffer9* indices,u32 indexBank)
{
    const u32 id = find(geometry->vb);
    if (id == count) return true;
    const u32 stride = geometry->vb_stride;
    const Source& source = sources[id];
    if (stride != source.stride || !vertices || first > source.count ||
        vertices > source.count - first || vertices > bankBytes / stride)
        return false;

    check_turn_pose();
    turn_request(id,first,vertices,active);
    if (learnNpp2 && Device.dwPrecacheFrame) {
        sawSweep = true;
        lastSweepFrame = Device.dwFrame;
        if (Device.dwPrecacheFrame == 1 && !replayed) {
            replayed = true;
            warm_previous_visit();
        }
    }
    const bool early = learnNpp2 && replayed && !Device.dwPrecacheFrame &&
        Device.dwFrame - lastSweepFrame <= 180;
    // Record the shader inputs when this static pass is first seen. Later
    // GetFunction listings can already have the active declaration patched in.
    if(meshPool && !cordon_mesh_pool_enabled() && !immutableBuffer && !keepTail && xr_test_order() && source.compactLayout){
        IDirect3DVertexShader9* shader=RCache.programmable_vs_xbox();
        if(shader && shader!=compact_fetch::last && source.uses_source_layout(id,geometry->dcl))
            compact_fetch::verify(shader);
    }
    Location& raw = shortcut ? rangesByKey.get(entries,id,first,(first^(first>>11)) + id*131u)
                             : entries[std::make_pair(id,first)];
    bool present=use_resident(raw,source,first,vertices);
    bool compact=false;
    const bool measuringReloads=meshPool && !cordon_mesh_pool_enabled() && !Device.dwPrecacheFrame && !keepTail && !immutableBuffer;
    if(meshPool && !Device.dwPrecacheFrame)recent.begin(Device.dwFrame,meshPool->clock);
    if(measuringReloads)pressure.advance(Device.dwFrame);
    if(!present && raw.packed && use_resident(*raw.packed,source,first,vertices) && compatible(id,source,geometry)){
        compact=true;present=true;
        if(!pressure.enabled)++quietPackedHits;
    }
    unsigned evictionGap=u32(-1),drawGap=u32(-1),priorPacked=0;
    if(measuringReloads && !present){
        // Only count the old prefix that actually left the pool. A new pass
        // requesting a different declaration must not look like an eviction.
        u32 retired=0;
        if(raw.count && !meshPool->resident(raw.generation,raw.meshSerial))retired=raw.count;
        if(raw.packed && raw.packed->count && !meshPool->resident(raw.packed->generation,raw.packed->meshSerial)
           && compatible(id,source,geometry) && raw.packed->count>retired)retired=raw.packed->count;
        if(retired)pressure.reload((retired<vertices?retired:vertices)*stride);
        // Compare reuse of the same prefix and compatible declaration.
        const Location* prior=NULL;
        if(raw.count>=vertices && raw.evictedFrame)prior=&raw;
        if(raw.packed && raw.packed->count>=vertices && raw.packed->evictedFrame &&
           (!prior || Device.dwFrame-raw.packed->evictedFrame < Device.dwFrame-prior->evictedFrame) &&
           compatible(id,source,geometry)){
            prior=raw.packed;priorPacked=1;
        }
        if(prior){
            evictionGap=Device.dwFrame-prior->evictedFrame;
            if(prior->seenTiles)drawGap=Device.dwFrame-prior->seenFrame;
        }
        const bool firstRequest=!(raw.count || (raw.packed && raw.packed->count));
        mixedWindow.add(Device.dwFrame,firstRequest,evictionGap!=u32(-1),vertices*stride);
        if(!sampledSignal && mixedWindow.ready(Device.dwFrame)){
            MEMORYSTATUS mem;mem.dwLength=sizeof(mem);GlobalMemoryStatus(&mem);
            sampledSignal=true;signalFrame=eviction_frame();signalFree=mem.dwAvailPhys;
        }
        const bool quick=evictionGap<=2;
        if(quick)++quickMisses;
        if((pressure.enabled || (quick && short_eviction_trial())) && xr_test_order() && compatible(id,source,geometry)){
            if(!pressure.enabled)++promoted;
            compact=true;
            if(!raw.packed)raw.packed=&entries[std::make_pair(id+sourceLimit,first)];
        }
    }
    if(present && !compact && pressure.enabled)++liveRawHits;
    Location& location=compact?*raw.packed:raw;
    const bool known=location.count!=0;
    if(compact)++compact_fetch::compactDraws;else ++compact_fetch::rawDraws;
    if (present) {
        ++hits;
    } else {
        const u32 bytes = vertices * stride;
        u32 index, offset;
        const u64 measured=xr_geometry_frame_probe::clock_if_enabled();
        if(meshPool && !Device.dwPrecacheFrame) {
            const bool live=known && meshPool->resident(location.generation,location.meshSerial);
            const u32 kind=!known ? 0 : location.count>=vertices ? 1 : live ? 2 : 3;
            ++missCount[kind];missBytes[kind]+=bytes;reclaimCost[4+kind]+=bytes;
        }
        if(pendingItems) plan_on_miss(id,first);
        if(meshPool){
            const unsigned sample=eviction_frame();
            const bool firstTurn=sample>=33 && sample<=84;
            const unsigned category=!(raw.count || (raw.packed && raw.packed->count))?0:
                (evictionGap!=u32(-1)?1:2);
            UploadCost before;
            if(firstTurn)before=cost;
            const bool timed=sample>=228 && sample<=242;
            const u64 begin=timed?stamp():0;
            if(!mesh_upload(source,first,vertices,location,false,compact))return false;
            if(firstTurn){
                EarlyCost& v=earlyCost[sample-33][category];
                ++v.calls;v.bytes+=bytes;v.convert+=cost.convert-before.convert;
                v.wait+=cost.wait-before.wait;v.read+=cost.read-before.read;
            }
            if(timed){
                RangeEvent event={stamp()-begin,id,first,vertices,evictionGap,drawGap,(u32)compact,priorPacked};
                turnSlice[sample-228].add(event,bytes);
            }
            if(compact)++packedUploads;
        }else{
            if (!reserve_range(bytes, stride, index, offset)) return false;
            if (!upload(source, first, vertices, index, offset, location)) return false;
        }
        if (measured) {
            xr_geometry_frame_probe::current.vertexTotal+=xr_geometry_frame_probe::clock_if_enabled()-measured;
            ++xr_geometry_frame_probe::current.vertexMisses;
            xr_geometry_frame_probe::current.vertexBytes+=bytes;
        }
        if (early) { ++earlyMisses; earlyMissBytes += bytes; }
        ++misses;
        transferred += bytes;
    }
    if (early && (!present || location.prepared)) {
        const u32 bytes = vertices * stride;
        if (location.prepared) usedWarmBytes += bytes;
        if (hintCount < sizeof(hints)/sizeof(hints[0]) && bytes <= 2*1024*1024 - hintBytes) {
            Hint& h = hints[hintCount++];
            h.id = id; h.first = first; h.vertices = vertices;
            hintBytes += bytes;
        }
        location.prepared = false;
    }
    const u32 gpuStride=compact?28:stride;
    if(meshPool && !Device.dwPrecacheFrame && location.bank!=slotLimit) {
        const u32 bytes=vertices*stride;
        const u32 tiles=(bytes+1023)/1024;
        const u32 age=Device.dwFrame-location.seenFrame;
        if(!present && location.seenTiles && age<=1)reclaimCost[11+age]+=bytes;
        if(age)location.seenTiles=0;
        if(tiles>location.seenTiles) {
            reclaimCost[10]+=tiles-location.seenTiles;
            location.seenTiles=(unsigned short)tiles;
        }
        location.seenFrame=Device.dwFrame;
    }
    draw_trace::add(0,id,first,vertices,stride,!present,location.bank,location.first*gpuStride);
    IDirect3DVertexBuffer9* selected=immutableBuffer;
    if(location.bank==slotLimit){++immutableDraws;if(!Device.dwPrecacheFrame)++playImmutableDraws;}
    else {Bank& bank=banks[location.bank];bank.access=++tick;selected=bank.buffer;
        if (spatial_priority_enabled) bank.last_draw_frame = Device.dwFrame;
        if(meshPool)meshPool->draw(location.generation,Device.dwFrame,vertices*gpuStride,!present,known,!Device.dwPrecacheFrame,reserve.protect()?1u:admissionMode);
        if(keepTail && location.generation!=bank.generation){bank.tail.submitted(location.first*stride);++tailDraws;}}
    const u32 part=(location.bank + (slotLimit+1)*indexBank)*2+(compact?1:0);
    const u32 addr=(u32)(ULONG_PTR)geometry;
    ref_geom& resident = shortcut ? bindingsByKey.get(bindings,geometry,part,(addr>>4)^(addr>>15)^(part*131u))
                                  : bindings[std::make_pair(geometry,part)];
    if (!resident) {
        if(compact){
            D3DVERTEXELEMENT9 decl[MAXD3DDECLLENGTH+1];
            const u32 length=geometry->dcl->dcl_code.size();
            if(length!=source.fieldCount+1)return false;
            compact_fetch::declaration(decl,&*geometry->dcl->dcl_code.begin(),length);
            resident.create(decl,selected,indices);
            if(!resident || resident->vb_stride!=28)return false;
        }else resident.create(&*geometry->dcl->dcl_code.begin(), selected, indices);
        if (!resident) return false;
    }
    resident->vertex_space_xbox = geometry->vertex_space_xbox;
    binding = &*resident;
    base = location.first;
    sample_binding(*binding);
    return true;
}
}
