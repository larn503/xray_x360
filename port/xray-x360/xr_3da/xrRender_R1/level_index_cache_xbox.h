#pragma once
#include "level_index_binding_xbox.h"
#include "geometry_frame_probe_xbox.h"
#include "../../xrCore/xr_chunk_header.h"
#include "../xrRender/ogf_geometry_le.h"

#include "../../xbox360/runtime/render/index_window_cost.h"
extern "C" bool geometry_index_snapshot(CStreamReader*,IndexWindowCost*,u32*);
extern "C" bool preview_index_groups();
namespace index_residency {
static SourceLookup<IDirect3DIndexBuffer9*> lookup;
const u32 bankIndices = 1024 * 1024;
const u32 bankLimit = 8;
struct Source {
    IDirect3DIndexBuffer9* identity;
    u32 position, count;
    u32 firstPage;
    IDirect3DIndexBuffer9* resident;
    BYTE* mapping;
};
struct Bank {
    IDirect3DIndexBuffer9* buffer;
    u32 used, generation;
    u64 access;
    u32 last_draw_frame;
};
struct Location {
    u32 bank, generation, offset, count;
    Location() : bank(0), generation(0), offset(0), count(0) {}
};
static CStreamReader* stream;
static MeshRangeStore smallRanges;
static IDirect3DIndexBuffer9* immutableBuffer;
static u32 immutableBytes, installed, draws, playDraws;
static void build_ranges(CStreamReader& input,u32 budget,bool direct) {
    const u32 size=smallRanges.plan(budget);
    if(!size)return;
    if(direct){
        IDirect3DIndexBuffer9* buf=NULL;
        HRESULT hr=HW.pDevice->CreateIndexBuffer(size,D3DUSAGE_WRITEONLY,D3DFMT_LE_INDEX16,D3DPOOL_MANAGED,&buf,0);
        if(SUCCEEDED(hr)){
            void* target=NULL;
            hr=buf->Lock(0,0,&target,0);
            if(SUCCEEDED(hr)){
                smallRanges.fill(input,static_cast<BYTE*>(target));
                hr=buf->Unlock();
                if(SUCCEEDED(hr)){immutableBuffer=buf;immutableBytes=size;return;}
            }
            buf->Release();
        }
        Msg("R1_IMMUTABLE_INDEX_FALLBACK bytes=%u hr=%08x",size,(u32)hr);
    }
    smallRanges.build_cpu(input);
}
static xr_vector<Source> sources;
static Bank banks[bankLimit];
static xr_cordon_spatial::BankPriority<bankLimit> spatial_priority;
static bool spatial_priority_enabled;
static bool spatial_priority_reclaim;
static unsigned spatial_priority_cold, spatial_priority_forced, spatial_priority_prefetch;
static unsigned spatial_priority_history_saved;
typedef xr_map<std::pair<u32,u32>,Location> LocationMap;
static LocationMap locations;
static u32 active, growthLimit = bankLimit, evictions, playFrame, playMisses;
static u64 tick, uploaded, playBytes, frameTicks, maxFrameTicks;

static u32 find(IDirect3DIndexBuffer9* ib)
{
    return lookup.find(sources.empty()?NULL:&sources[0],sources.size(),ib);
}

static u32 count(IDirect3DIndexBuffer9* ib)
{
    const u32 id=find(ib);
    return id<sources.size() ? sources[id].count : 0;
}

// Validation views can share pages until the last visual that references them.
const u32 pageBytes = 32 * 1024, pagesPerSlab = 4, slotLimit = 256;
struct Page {
    u32 lastVisual;
    BYTE* data;
    bool staged;
};
static xr_vector<Page> pages;
static BYTE* slabs[slotLimit / pagesPerSlab];
static u32 owners[slotLimit], slots, visual, pageReads, directReads, maxScratch;
static u64 validationBytes;
static bool orderedVisuals;
// Reuse bytes already read by visual validation. This is the first ordinary
// bank, with the usual generation checks and eviction policy once drawing starts.
#include "../../xbox360/runtime/render/resident_indices.h"
static bool warmSmall;
static BYTE* warmMapping;
static u32 warmBytes, warmRanges;

static void warm_index(u32 id, u32 first, u32 n, const BYTE* data)
{
    if (!warmSmall || !orderedVisuals || n>256 || warmBytes+2*n>1024*1024)
        return;
    if (!warmMapping) {
        if (active) return;
        IDirect3DIndexBuffer9* buffer = NULL;
        if (FAILED(HW.pDevice->CreateIndexBuffer(2*bankIndices,D3DUSAGE_WRITEONLY,
                D3DFMT_LE_INDEX16,D3DPOOL_MANAGED,&buffer,0))) {
            warmSmall=false;
            return;
        }
        void* mapping=NULL;
        if (FAILED(buffer->Lock(0,0,&mapping,0))) {
            buffer->Release();
            warmSmall=false;
            return;
        }
        banks[0].buffer=buffer;
        active=1;
        warmMapping=static_cast<BYTE*>(mapping);
    }
    Location& loc=locations[std::make_pair(id,first)];
    if (loc.count>=n) return;
    Bank& bank=banks[0];
    CopyMemory(warmMapping+2*bank.used,data,2*n);
    loc.bank=0;
    loc.generation=bank.generation;
    loc.offset=bank.used;
    loc.count=n;
    bank.used+=n;
    warmBytes+=2*n;
    ++warmRanges;
}


static bool remember(CStreamReader& input,u32 n,IDirect3DIndexBuffer9** identity)
{
    if (!n || n>bankIndices || n>input.elapsed()/2) return false;
    if (FAILED(HW.pDevice->CreateIndexBuffer(2,D3DUSAGE_WRITEONLY,D3DFMT_LE_INDEX16,
            D3DPOOL_MANAGED,identity,0))) return false;
    Source s={*identity,input.tell(),n,pages.size(),NULL,NULL};
    create_resident(s);
    const Page empty = {0,0,false};
    pages.insert(pages.end(),(2*n + pageBytes-1)/pageBytes,empty);
    input.advance(2*n);
    sources.push_back(s);
    return true;
}

static bool plan_visuals(IReader& directory, const xr_vector<IDirect3DIndexBuffer9*>& indices)
{
    // Only use physical iteration when it produces exactly the stock numeric order.
    directory.rewind();
    BYTE* bytes = static_cast<BYTE*>(directory.pointer());
    const u32 size = directory.length();
    u32 pos = 0, id = 0;
    while (pos < size) {
        xr_chunk_header h;
        if (!xr_decode_chunk_header(bytes+pos,size-pos,&h) || h.raw_id != id || !h.size)
            return false;
        IReader child(bytes+pos+8,h.size);
        xr_ogf_geometry_fields mesh;
        if (xr_ogf_read_geometry_le(child,&mesh) && mesh.index_buffer < indices.size()) {
            const u32 owner = find(indices[mesh.index_buffer]);
            if (owner < sources.size()) {
                const Source& s = sources[owner];
                if (mesh.index_base <= s.count && mesh.index_count <= s.count-mesh.index_base) {
                    const u32 first = 2*mesh.index_base/pageBytes;
                    const u32 last = (2*(mesh.index_base+mesh.index_count)-1)/pageBytes;
                    for (u32 p=first; p<=last; ++p) pages[s.firstPage+p].lastVisual=id;
                }
            }
        }
        pos += 8+h.size;
        ++id;
    }
    return true;
}

static BYTE* load_page(const Source& s,u32 local)
{
    const u32 id = s.firstPage+local;
    Page& page = pages[id];
    if (page.lastVisual<visual) page.lastVisual=visual;
    if (page.data) return page.data;
    u32 slot = 0;
    while (slot<slots && pages[owners[slot]].lastVisual>=visual) ++slot;
    if (slot==slotLimit) return 0;
    if (slot==slots) {
        if (slot%pagesPerSlab==0) {
            slabs[slot/pagesPerSlab]=static_cast<BYTE*>(VirtualAlloc(NULL,pageBytes*pagesPerSlab,
                MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
            if (!slabs[slot/pagesPerSlab]) return 0;
        }
        ++slots;
    } else pages[owners[slot]].data=0;
    owners[slot]=id;
    page.data=slabs[slot/pagesPerSlab]+(slot%pagesPerSlab)*pageBytes;
    const u32 offset=local*pageBytes;
    const u32 bytes=_min(pageBytes,2*s.count-offset);
    stream->seek(s.position+offset);
    stream->r(page.data,bytes);
    stage_page(s,local,page.data,bytes);
    ++pageReads;
    validationBytes+=bytes;
    return page.data;
}

static const BYTE* read(IDirect3DIndexBuffer9* ib,u32 first,u32 n,xr_vector<BYTE>& temporary)
{
    const u32 id=find(ib);
    if (id==sources.size()) return 0;
    const Source& s=sources[id];
    if (!n || first>s.count || n>s.count-first) return 0;
    const u32 start=2*first, size=2*n;
    if (orderedVisuals && size<=pageBytes-start%pageBytes) {
        BYTE* data=load_page(s,start/pageBytes);
        if (data) {
            const BYTE* payload=data+start%pageBytes;
            warm_index(id,first,n,payload);
            return payload;
        }
    }
    temporary.resize(size);
    if (orderedVisuals) {
        maxScratch=_max(maxScratch,(u32)temporary.capacity());
        u32 copied=0;
        while (copied<size) {
            const u32 offset=start+copied;
            BYTE* data=load_page(s,offset/pageBytes);
            if (!data) break;
            const u32 length=_min(size-copied,pageBytes-offset%pageBytes);
            CopyMemory(&temporary[copied],data+offset%pageBytes,length);
            copied+=length;
        }
        if (copied==size) {
            warm_index(id,first,n,&temporary[0]);
            return &temporary[0];
        }
    }
    stream->seek(s.position+start);
    stream->r(&temporary[0],size);
    if (!pages.empty()) { ++directReads; validationBytes+=size; }
    warm_index(id,first,n,&temporary[0]);
    return &temporary[0];
}

static void finish_validation()
{
    if (warmMapping) {
        if (FAILED(banks[0].buffer->Unlock())) {
            // No draws have used this bank. Discard every tentative binding.
            locations.clear();
            banks[0].buffer->Release();
            ZeroMemory(&banks[0],sizeof(banks[0]));
            active=warmBytes=warmRanges=0;
        }
        warmMapping=NULL;
        Msg("R1_INDEX_PREWARM ranges=%u bytes=%u",warmRanges,warmBytes);
    }
    warmSmall=false;
    if (pages.empty()) return;
    finish_residents();
    const u32 slabCount=(slots+pagesPerSlab-1)/pagesPerSlab;
    Msg("R1_INDEX_VALIDATION ordered=%u pages=%u reads=%u direct=%u bytes=%I64u pool=%u scratch=%u directory=%u",
        (u32)orderedVisuals,pages.size(),pageReads,directReads,validationBytes,
        slabCount*pagesPerSlab*pageBytes,maxScratch,pages.capacity()*sizeof(Page));
    for (u32 i=0; i<slabCount; ++i) {
        VirtualFree(slabs[i],0,MEM_RELEASE);
        slabs[i]=0;
    }
    xr_vector<Page>().swap(pages);
    slots=visual=pageReads=directReads=maxScratch=0;
    validationBytes=0;
    orderedVisuals=false;
}

#include "../../xbox360/runtime/render/far_index_ranges.inc"
#include "../../xbox360/runtime/render/index_group.h"

static u32 spatial_demand_slot()
{
    return growthLimit ? growthLimit - 1 : 0;
}

static bool choose_bank(u32 n,u32& selected,bool recycle,bool inner)
{
    for (selected=0; selected<active; ++selected)
        if ((recycle || selected < spatial_demand_slot()) &&
            n<=dynamic_indices(selected)-banks[selected].used) return true;
    if (active<(recycle ? growthLimit : spatial_demand_slot()) && n<=dynamic_indices(active)) {
        if (SUCCEEDED(HW.pDevice->CreateIndexBuffer(2*dynamic_indices(active),D3DUSAGE_WRITEONLY,
                D3DFMT_LE_INDEX16,D3DPOOL_MANAGED,&banks[active].buffer,0))) {
            ++active;
            return true;
        }
        growthLimit=active;
        Msg("R1_INDEX_GROWTH_LIMIT banks=%u",active);
    }
    if (!recycle) {
        if (!inner || !spatial_priority_enabled || !spatial_priority_reclaim)
            return false;
        selected = active;
        for (u32 slot = 0; slot < active; ++slot) {
            if (slot < spatial_demand_slot() && n <= dynamic_indices(slot) &&
                !spatial_priority.held(slot, banks[slot].generation) &&
                xr_cordon_spatial::draw_has_cooled(Device.dwFrame, banks[slot].last_draw_frame) &&
                !banks[slot].buffer->IsBusy() &&
                (selected == active || spatial_priority.prefer(banks, slot, selected)))
                selected = slot;
        }
        if (selected == active)
            return false;
        Bank& cold = banks[selected];
        cold.used = 0;
        ++cold.generation;
        ++evictions;
        ++spatial_priority_prefetch;
        spatial_priority_reclaim = false;
        return true;
    }
    selected=active;
    for (u32 i=0; i<active; ++i)
        if (n<=dynamic_indices(i) && (selected==active || banks[i].access<banks[selected].access)) selected=i;
    if (selected==active) return false;
    if (spatial_priority_enabled) {
        u32 cold = active;
        for (u32 slot = 0; slot < active; ++slot) {
            if (n <= dynamic_indices(slot) && (slot == spatial_demand_slot() ||
                !spatial_priority.held(slot, banks[slot].generation)) &&
                (cold == active || spatial_priority.prefer(banks, slot, cold)))
                cold = slot;
        }
        if (cold < active && (cold == selected ||
            xr_cordon_spatial::draw_has_cooled(Device.dwFrame, banks[cold].last_draw_frame))) {
            selected = cold;
            ++spatial_priority_cold;
        } else {
            ++spatial_priority_forced;
            if (spatial_priority.recent(selected, banks[selected].generation)) {
                u32 other = active;
                for (u32 slot = 0; slot < active; ++slot)
                    if (n <= dynamic_indices(slot) && !spatial_priority.recent(slot, banks[slot].generation) &&
                        xr_cordon_spatial::draw_has_cooled(Device.dwFrame, banks[slot].last_draw_frame) &&
                        !banks[slot].buffer->IsBusy() && (other == active || banks[slot].access < banks[other].access))
                        other = slot;
                if (other < active) {
                    selected = other;
                    ++spatial_priority_history_saved;
                }
            }
        }
    }
    Bank& bank=banks[selected];
    bank.buffer->BlockUntilNotBusy();
    bank.used=0;
    ++bank.generation;
    ++evictions;
    return true;
}

static bool resolve_internal(IDirect3DIndexBuffer9*& ib,u32 first,u32 n,u32& base,u32& bindingId,bool recycle,bool inner=false)
{
    const u32 id=find(ib);
    if (id==sources.size()) return true;
    const Source& s=sources[id];
    if (!n || first>s.count || n>s.count-first) return false;
    if (s.resident && !s.mapping) {
        ib=s.resident;
        base=first;
        bindingId=bankLimit+2;
        if (!Device.dwPrecacheFrame) ++retainedDraws;
        return true;
    }
    Location& loc=locations[std::make_pair(id,first)];
    // bankLimit is outside the dynamic bank array. This buffer lives until level unload.
    const bool reusable=loc.count>=n && (loc.bank==bankLimit || banks[loc.bank].generation==loc.generation);
    if (!reusable && recycle && spatial_panorama_mode) {
        u32 parent;
        if (spatial_panorama_index_base(id,first,n,parent)) {
            const LocationMap::const_iterator covering = locations.find(std::make_pair(id,parent));
            if (covering != locations.end()) {
                const Location& range = covering->second;
                const u32 offset = first - parent;
                if (range.bank < active && range.generation == banks[range.bank].generation &&
                    offset <= range.count && n <= range.count - offset) {
                    Bank& bank = banks[range.bank];
                    bank.access = ++tick;
                    bank.last_draw_frame = Device.dwFrame;
                    loc.bank = range.bank;
                    loc.generation = range.generation;
                    loc.offset = range.offset + offset;
                    loc.count = n;
                    ib = bank.buffer;
                    base = loc.offset;
                    bindingId = loc.bank + 1;
                    return true;
                }
            }
        }
    }
    if(!reusable && immutableBuffer){
        u32 packed=0;
        if(smallRanges.offset(s.position+2*first,2*n,packed)){
            loc.bank=bankLimit;loc.offset=packed/2;loc.count=n;++installed;
        }
    }
    if(loc.bank==bankLimit && loc.count>=n){
        ib=immutableBuffer;base=loc.offset;bindingId=bankLimit+1;
        ++draws;if(!Device.dwPrecacheFrame)++playDraws;
        return true;
    }
    if (!reusable) {
        using namespace xr_geometry_frame_probe;
        const u64 measured=clock_if_enabled();
        LARGE_INTEGER begin,end;
        const bool playing=!Device.dwPrecacheFrame;
        if (playing) QueryPerformanceCounter(&begin);
        u32 selected;
        if (!choose_bank(n,selected,recycle,inner)) return false;
        Bank& bank=banks[selected];
        void* mapped=0;
        if (FAILED(bank.buffer->Lock(0,0,&mapped,D3DLOCK_NOOVERWRITE))) return false;
        const u64 ioStart=clock_if_enabled();
        const u32 pos=s.position+2*first;
        BYTE* dest=static_cast<BYTE*>(mapped)+2*bank.used;
        const BYTE* cached=smallRanges.lookup(pos,2*n);
        if(cached) CopyMemory(dest,cached,2*n);
        else if (!prepared_geometry::read(prepared_geometry::indices,id,first,n,dest)) {
            cached=visible_indices::read(ib,first,n,pos);
            if(cached) CopyMemory(dest,cached,2*n);
            else {stream->seek(pos);stream->r(dest,2*n);}
        }
        const u64 ioEnd=clock_if_enabled();
        if (FAILED(bank.buffer->Unlock())) return false;
        if (measured) { current.indexRead+=ioEnd-ioStart; current.indexTotal+=clock_if_enabled()-measured; ++current.indexMisses; current.indexBytes+=2*n; }
        loc.bank=selected;
        loc.generation=bank.generation;
        loc.offset=bank.used;
        loc.count=n;
        bank.used+=n;
        uploaded+=2*n;
        if (playing) {
            QueryPerformanceCounter(&end);
            if (playFrame!=Device.dwFrame) { playFrame=Device.dwFrame; frameTicks=0; }
            frameTicks+=end.QuadPart-begin.QuadPart;
            if (maxFrameTicks<frameTicks) maxFrameTicks=frameTicks;
            playBytes+=2*n;
            ++playMisses;
        }
    }
    Bank& bank=banks[loc.bank];
    bank.access=++tick;
    if (recycle && spatial_priority_enabled) bank.last_draw_frame = Device.dwFrame;
    ib=bank.buffer;
    base=loc.offset;
    bindingId=loc.bank+1;
    return true;
}

static bool resolve(IDirect3DIndexBuffer9*& ib,u32 first,u32 n,u32& base,u32& bindingId)
{
    return resolve_internal(ib,first,n,base,bindingId,true);
}

static void close()
{
    if (!stream) return;
    {
        using namespace visible_indices;
        finish();
        Msg("R1_INDEX_GROUP attempts=%u accepted=%u hits=%u mismatch=%u base_reads=%I64u reads=%I64u base_seeks=%I64u seeks=%I64u base_bytes=%I64u bytes=%I64u",
            attempts,accepted,hits,mismatches,baseTotals[0],actualTotals[0],baseTotals[1],actualTotals[1],baseTotals[2],actualTotals[2]);
        attempts=accepted=hits=mismatches=0;
        ZeroMemory(baseTotals,sizeof(baseTotals));ZeroMemory(actualTotals,sizeof(actualTotals));
    }
    Msg("R1_SOURCE_LOOKUP kind=index mode=%u calls=%u scans=%u comparisons=%u",lookup.enabled,lookup.calls,lookup.scans,lookup.comparisons);
    lookup.begin(false);
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    u32 dynamicBytes=0;
    for (u32 i=0; i<active; ++i) dynamicBytes+=2*dynamic_indices(i);
    Msg("R1_INDEX_PIN_SUMMARY pinned=%u dynamic=%u draws=%u play_draws=%u ticks=%I64u",
        pinnedAllocation,dynamicBytes,draws,playDraws,pinBuildTicks);
    Msg("R1_INDEX_RESIDENCY banks=%u allocated=%u uploaded=%I64u evictions=%u gameplay_misses=%u gameplay_bytes=%I64u max_frame_ticks=%I64u frequency=%I64d",
        active,dynamicBytes+pinnedAllocation,uploaded,evictions,playMisses,playBytes,maxFrameTicks,freq.QuadPart);
    finish_validation();
    ZeroMemory(&xr_level_indices_xbox,sizeof(xr_level_indices_xbox));
    RCache.set_Indices(NULL);
    close_residents();
    for (u32 i=0; i<active; ++i) {
        banks[i].buffer->BlockUntilNotBusy();
        banks[i].buffer->Release();
    }
    ZeroMemory(banks,sizeof(banks));
    warmBytes=warmRanges=0;
    xr_vector<Source>().swap(sources);
    locations.clear();
    Msg("R1_IMMUTABLE_INDEX bytes=%u installs=%u draws=%u play_draws=%u",immutableBytes,installed,draws,playDraws);
    if(immutableBuffer){immutableBuffer->BlockUntilNotBusy();immutableBuffer->Release();immutableBuffer=NULL;}
    immutableBytes=installed=draws=playDraws=pinnedAllocation=0;
    pinBuildTicks=0;
    smallRanges.reset("indices");
    stream->close(); stream=0;
    active=evictions=playFrame=playMisses=0;
    tick=uploaded=playBytes=frameTicks=maxFrameTicks=0;
    growthLimit=bankLimit;
}
}
