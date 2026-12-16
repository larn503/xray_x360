#include "far_bank_budget.h"

static u32 pinnedAllocation;
static u64 pinBuildTicks;

static void collect_far_tree(IReader& visualChunk, const xr_vector<IDirect3DIndexBuffer9*>& originals,
                             const xr_vector<FSlideWindowItem>& windows)
{
    xr_ogf_geometry_fields mesh;
    u32 pool;
    if (!xr_ogf_read_geometry_le(visualChunk,&mesh) || mesh.index_buffer>=originals.size() ||
        !xr_ogf_read_swi_reference_le(visualChunk,&pool) || pool>=windows.size()) return;
    const FSlideWindowItem& item=windows[pool];
    if (!item.count || !item.sw) return;
    const FSlideWindow& distant=item.sw[item.count-1];
    const u32 length=3u*distant.num_tris;
    if (!length || distant.offset>mesh.index_count || length>mesh.index_count-distant.offset) return;
    const u32 id=find(originals[mesh.index_buffer]);
    if (id>=sources.size()) return;
    const Source& source=sources[id];
    if (mesh.index_base>source.count || mesh.index_count>source.count-mesh.index_base) return;
    u32 first,count;
    level_lod_index_span(mesh.index_count,distant.offset,length,first,count);
    const u32 pos=source.position+2*(mesh.index_base+first);
    smallRanges.consider(pos,2*count,stream->length(),far_index_budget::pinnedLimit);
}

static void install_far_trees()
{
    using namespace far_index_budget;
    R_ASSERT2(!active && !immutableBuffer && growthLimit==lastBank+1 && 2*bankIndices==bankBytes,
        "Far index buffer budget changed");
    LARGE_INTEGER start,finish;
    QueryPerformanceCounter(&start);
    const u32 payload=smallRanges.plan(pinnedLimit);
    const u32 allocation=pinned_size(payload);
    if (!allocation) return;

    // Allocate the normal first bank first so an optional buffer cannot block it.
    IDirect3DIndexBuffer9* first=NULL;
    IDirect3DIndexBuffer9* pinned=NULL;
    HRESULT hr=HW.pDevice->CreateIndexBuffer(bankBytes,D3DUSAGE_WRITEONLY,
        D3DFMT_LE_INDEX16,D3DPOOL_MANAGED,&first,0);
    if (SUCCEEDED(hr))
        hr=HW.pDevice->CreateIndexBuffer(allocation,D3DUSAGE_WRITEONLY,
            D3DFMT_LE_INDEX16,D3DPOOL_MANAGED,&pinned,0);
    if (SUCCEEDED(hr)) {
        void* target=NULL;
        hr=pinned->Lock(0,0,&target,0);
        if (SUCCEEDED(hr)) {
            smallRanges.fill(*stream,static_cast<BYTE*>(target));
            hr=pinned->Unlock();
        }
    }
    if (FAILED(hr)) {
        if (pinned) pinned->Release();
        if (first) first->Release();
        smallRanges.reset("far-index-fallback");
        Msg("R1_INDEX_PIN_FALLBACK bytes=%u hr=%08x",allocation,(u32)hr);
        return;
    }
    banks[0].buffer=first;
    active=1;
    immutableBuffer=pinned;
    immutableBytes=payload;
    pinnedAllocation=allocation;
    QueryPerformanceCounter(&finish);
    pinBuildTicks=finish.QuadPart-start.QuadPart;
    Msg("R1_INDEX_PIN_READY payload=%u allocated=%u spans=%u last_capacity=%u ticks=%I64u",
        payload,allocation,smallRanges.span_count(),capacity_bytes(lastBank,allocation),pinBuildTicks);
}

static u32 dynamic_indices(u32 slot)
{
    return far_index_budget::capacity_bytes(slot,pinnedAllocation)/2;
}
