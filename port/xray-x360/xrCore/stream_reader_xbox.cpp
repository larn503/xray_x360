#include "stdafx.h"
#include "stream_reader.h"

#ifdef _XBOX
extern "C" bool geometry_sparse_requested();
#include "../xbox360/runtime/render/index_window_cost.h"
#include "../xbox360/runtime/session/packed_index_response.h"
#include "../xbox360/runtime/session/partition_cache.h"
extern "C" bool geometry_partitioned_retention();
#include "../xbox360/runtime/render/vertex_window_cost.h"
extern "C" unsigned geometry_index_edge_frame();
extern "C" bool geometry_packed_index_response_enabled();
extern "C" bool geometry_combined_reads();
extern "C" bool geometry_keep_vertex_spans();
extern "C" bool geometry_record_reads();
extern "C" bool geometry_vertex_seek_extent_enabled();
extern "C" unsigned geometry_turn_step();
extern "C" unsigned geometry_turn_visit();
namespace {
#include "../xbox360/runtime/render/geometry_working_set_trace.h"
static u32 allocationFallbacks;
extern "C" unsigned geometry_window_fallbacks(){return allocationFallbacks;}
// Per-chunk counters: logical baseline, predicted coalesced, actual device I/O (including time).
static u64 chunkTotals[2][10]={};

struct GeometryStream {
    CStreamReader* owner;
    bool sparse,combined;
    u8* backing;
    u32 storageBytes;
    void* indexResponse;
    bool packedIndexResponse;
    u32 devicePosition, lastMemoryCheck, edgeBytesSaved, edgeReadsSaved, minimumEdgeFree;
    bool edgeAttempted, edgeDropped;
    ChunkWindows windows;
    ChunkTrace trace;
    u32 hintedEnd,nextSeekExtent,actualFills,actualSeeks,actualBytes;
    u32 filePosition, nextReadLimit, begin,end,ownFills,ownSeeks,ownBytes;
};
GeometryStream streams[2]={};
PartitionedGeometry* partitionedRetention;
bool partitionedRetentionTried;
u32 partitionedRetentionFrame;
static_assert(sizeof(PartitionedGeometry)<=sizeof(IndexResponseCache),"Geometry cache byte budget");

static void update_partitioned_retention() {
    if (!geometry_partitioned_retention() || !streams[0].owner || !streams[1].owner ||
        !streams[0].combined || !streams[1].combined || geometry_packed_index_response_enabled()) return;
    const u32 frame=geometry_index_edge_frame();
    if (!frame || (partitionedRetentionTried && (!partitionedRetention || frame-partitionedRetentionFrame<16))) return;
    partitionedRetentionFrame=frame;
    MEMORYSTATUS memory={sizeof(memory)};
    GlobalMemoryStatus(&memory);
    if (!partitionedRetentionTried) {
        partitionedRetentionTried=true;
        if (memory.dwAvailPhys>=27u*1024*1024+sizeof(PartitionedGeometry)) {
            partitionedRetention=static_cast<PartitionedGeometry*>(VirtualAlloc(NULL,sizeof(PartitionedGeometry),
                MEM_COMMIT | MEM_RESERVE,PAGE_READWRITE));
        }
        if (partitionedRetention) {
            partitionedRetention->initialize();
            streams[0].edgeAttempted=streams[1].edgeAttempted=true;
        }
        Msg("CORDON_PARTITION_RETENTION visit=%u active=%u bytes=%u minimum_free=%u",geometry_turn_visit(),
            partitionedRetention ? 1u : 0u,unsigned(sizeof(PartitionedGeometry)),memory.dwAvailPhys);
    } else if (memory.dwAvailPhys<26u*1024*1024) {
        VirtualFree(partitionedRetention,0,MEM_RELEASE);
        partitionedRetention=NULL;
        Msg("CORDON_PARTITION_RETENTION_DROP visit=%u minimum_free=%u",geometry_turn_visit(),memory.dwAvailPhys);
    }
}
u64 fills=0, fetched=0, ioTicks=0, seeks=0;
static void update_index_response(GeometryStream& state, u32 fileSize) {
    const u32 frame = geometry_index_edge_frame();
    if (!frame || state.edgeDropped) return;
    if (state.edgeAttempted && (!state.indexResponse || frame - state.lastMemoryCheck < 16)) return;
    if (fileSize > IndexResponseCache::directoryCount * IndexResponseCache::pageBytes) return;
    state.lastMemoryCheck = frame;
    MEMORYSTATUS memory = {sizeof(memory)};
    GlobalMemoryStatus(&memory);
    const u32 available = memory.dwAvailPhys;
    if (!state.edgeAttempted) {
        state.edgeAttempted = true;
        state.minimumEdgeFree = available;
        state.packedIndexResponse = geometry_packed_index_response_enabled();
        const u32 bytes = state.packedIndexResponse ? sizeof(PackedIndexResponseCache) : sizeof(IndexResponseCache);
        if (available < 27u * 1024 * 1024 + bytes) return;
        state.indexResponse = VirtualAlloc(NULL, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (!state.indexResponse) return;
        if (state.packedIndexResponse) static_cast<PackedIndexResponseCache*>(state.indexResponse)->initialize();
        else static_cast<IndexResponseCache*>(state.indexResponse)->initialize();
        return;
    }
    if (available < state.minimumEdgeFree) state.minimumEdgeFree = available;
    if (available < 26u * 1024 * 1024) {
        VirtualFree(state.indexResponse, 0, MEM_RELEASE);
        state.indexResponse = NULL;
        state.edgeDropped = true;
    }
}

GeometryStream* lookup(CStreamReader* reader) {
    for(unsigned i=0;i<2;++i)
        if(streams[i].owner==reader) return &streams[i];
    return NULL;
}
}
extern "C" void geometry_chunk_totals(u64* out) {CopyMemory(out,chunkTotals,sizeof(chunkTotals));}
static bool geometry_snapshot(unsigned chunk,CStreamReader* reader,IndexWindowCost* out,u32* counts) {
    GeometryStream* state=lookup(reader);
    if(state!=&streams[chunk] || !state->combined)return false;
    out->windows=state->windows;out->first=state->begin;out->end=state->end;
    out->limit=reader->length();out->reads=out->seeks=out->bytes=0;
    counts[0]=state->actualFills;counts[1]=state->actualSeeks;counts[2]=state->actualBytes;
    return true;
}
extern "C" bool geometry_index_snapshot(CStreamReader* reader,IndexWindowCost* out,u32* counts) {
    return geometry_snapshot(1,reader,out,counts);
}
extern "C" bool geometry_vertex_snapshot(CStreamReader* reader,IndexWindowCost* out,u32* counts) {
    GeometryStream* state=lookup(reader);
    // The normal batch estimator models sparse seeks. Eager vertex windows
    // must continue using their own unchanged logical accounting.
    return state && state->sparse && geometry_snapshot(0,reader,out,counts);
}
extern "C" bool geometry_vertex_eager_snapshot(CStreamReader* reader,VertexWindowCost* out,u64* counts) {
    const GeometryStream* state=lookup(reader);
    if(state!=&streams[0] || !state->combined || state->sparse) return false;
    static_assert(VertexBatchWindows::maxRanges==ChunkWindows::maxRanges,"Window snapshot range count");
    out->windows.cursor=state->windows.cursor;
    out->windows.used=state->windows.used;
    out->windows.head=state->windows.head;
    for (unsigned i=0;i<state->windows.used;++i) {
        const ChunkWindows::Range& from=state->windows.ranges[i];
        VertexBatchWindows::Range& to=out->windows.ranges[i];
        to.first=from.first; to.length=from.length; to.offset=from.offset; to.span=from.span;
    }
    out->first=state->begin;
    out->end=state->end;
    out->limit=reader->length();
    out->storage=state->storageBytes;
    out->extentAtSeek=geometry_vertex_seek_extent_enabled();
    out->reads=out->seeks=out->bytes=0;
    for (unsigned i=0;i<3;++i) counts[i]=chunkTotals[0][6+i];
    return true;
}
extern "C" void geometry_read_extent(CStreamReader* reader,u32 pos,u32 length) {
    GeometryStream* state=lookup(reader);
    if(state && pos==reader->tell() && length<=reader->length()-pos)state->hintedEnd=pos+length;
}
// The eager physical fill can start inside seek(), before the first read.
extern "C" void geometry_seek_vertex_extent(CStreamReader* reader,u32 pos,u32 length) {
    GeometryStream* state=lookup(reader);
    if (state==&streams[0] && state->combined && !state->sparse &&
        geometry_vertex_seek_extent_enabled() && length &&
        pos<=reader->length() && length<=reader->length()-pos) {
        state->nextSeekExtent=pos+length;
    }
    reader->seek(pos);
    geometry_read_extent(reader,pos,length);
}
extern "C" bool geometry_window_state(CStreamReader* reader,u32* out) {
    GeometryStream* s=lookup(reader);
    if (!s) return false;
    out[0]=s->begin;out[1]=s->end;out[2]=s->filePosition;out[3]=s->sparse;
    out[4]=s->ownFills;out[5]=s->ownSeeks;out[6]=s->ownBytes;
    return true;
}
extern "C" void geometry_io_sample(u64* values) {
    values[0]=fills; values[1]=fetched; values[2]=ioTicks; values[3]=seeks;
}
bool CStreamReader::construct_xbox(const char* path, u32 start_offset,
    u32 file_size, u32 archive_size, u32 window_size)
{
    if (!path || !*path || strlen(path) >= sizeof(m_xbox_path) ||
        file_size > 0x7fffffffu ||
        start_offset > archive_size || file_size > archive_size - start_offset)
        return false;
    HANDLE file = CreateFileA(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD high = 0;
    const DWORD actual = GetFileSize(file, &high);
    if (high || actual == INVALID_FILE_SIZE || actual != archive_size) {
        CloseHandle(file);
        return false;
    }
    m_file_mapping_handle = file;
    strcpy_s(m_xbox_path, sizeof(m_xbox_path), path);
    m_start_offset = start_offset;
    m_file_size = file_size;
    m_archive_size = archive_size;
    m_window_size = window_size ? window_size : 1;
    if (m_window_size > 1024u * 1024u) m_window_size = 1024u * 1024u;
    const u32 allocation = m_file_size && m_file_size < m_window_size ?
        m_file_size : m_window_size;
    m_current_map_view_of_file = xr_alloc<u8>(allocation);
    if (!m_current_map_view_of_file) {
        CloseHandle(file);
        m_file_mapping_handle = INVALID_HANDLE_VALUE;
        return false;
    }
    map(0);
    return true;
}

void CStreamReader::construct(const HANDLE&, const u32&, const u32&,
    const u32&, const u32&)
{
    R_ASSERT2(false, "Xbox stream reader requires construct_xbox(path)");
}

void CStreamReader::destroy()
{
    GeometryStream* state=lookup(this);
    if(state) {
        if (partitionedRetention) {
            Msg("CORDON_PARTITION_RETENTION_TOTALS visit=%u vertex_hits=%u index_hits=%u vertex_saved=%u index_saved=%u",
                geometry_turn_visit(),streams[0].edgeReadsSaved,streams[1].edgeReadsSaved,
                streams[0].edgeBytesSaved,streams[1].edgeBytesSaved);
            VirtualFree(partitionedRetention,0,MEM_RELEASE);
            partitionedRetention=NULL;
        }
        if (state==&streams[0] || !streams[0].owner) partitionedRetentionTried=false;
        state->trace.close(state->actualFills,state->actualSeeks,state->actualBytes);
        if (state->edgeAttempted) {
            Msg("CORDON_INDEX_EDGES visit=%u active=%u dropped=%u bytes=%u reads_saved=%u saved=%u minimum_free=%u",
                geometry_turn_visit(), state->indexResponse ? 1u : 0u, state->edgeDropped ? 1u : 0u,
                state->indexResponse ? (state->packedIndexResponse ? sizeof(PackedIndexResponseCache) : sizeof(IndexResponseCache)) : 0u, state->edgeReadsSaved,
                state->edgeBytesSaved, state->minimumEdgeFree);
        }
        if (state->indexResponse && state->packedIndexResponse) {
            const PackedIndexResponseCache::Metadata& stats = static_cast<PackedIndexResponseCache*>(state->indexResponse)->state;
            Msg("CORDON_INDEX_PACKED cells=%u packed=%u raw=%u evictions=%u",
                PackedIndexResponseCache::cellCount, stats.packedStores, stats.rawStores, stats.evictions);
        }
        if (state->indexResponse) {
            VirtualFree(state->indexResponse, 0, MEM_RELEASE);
            state->indexResponse = NULL;
        }
        if(state->backing){VirtualFree(state->backing,0,MEM_RELEASE);state->backing=NULL;}
        state->owner=NULL;
    }
    unmap();
    if (m_file_mapping_handle != INVALID_HANDLE_VALUE) {
        CloseHandle(m_file_mapping_handle);
        m_file_mapping_handle = INVALID_HANDLE_VALUE;
    }
}

void CStreamReader::map(const u32& new_offset)
{
    R_ASSERT(new_offset <= m_file_size);
    u32 length = m_file_size - new_offset;
    if (length > m_window_size) length = m_window_size;
    GeometryStream* state=lookup(this);
    LARGE_INTEGER started;
    if(state) {
        QueryPerformanceCounter(&started);
        if(state->nextReadLimit && length>state->nextReadLimit) length=state->nextReadLimit;
        state->nextReadLimit=0;
    }
    u32 absolute=m_start_offset+new_offset;
    u32 lengthToRead=length;
    u8* destination=(u8*)m_current_map_view_of_file;
    bool reposition=true;
    u64* totals=NULL;
    ChunkWindows::Plan plan={};
    if(state) {
        const unsigned chunk=(unsigned)(state-streams);
        totals=chunkTotals[chunk];
        reposition=!state->sparse || state->filePosition!=new_offset;
        ++state->ownFills;state->ownBytes+=length;state->ownSeeks+=reposition;
        ++totals[0];totals[1]+=reposition;totals[2]+=length;
        state->begin=new_offset;state->end=state->filePosition=new_offset+length;
        plan=state->windows.prepare(new_offset,length,state->hintedEnd,m_file_size,state->storageBytes);
        totals[3]+=plan.bytes!=0;totals[4]+=plan.seek;totals[5]+=plan.bytes;
        if(state->combined) {
            lengthToRead=plan.bytes;reposition=plan.seek;
            // The following read can overwrite the old slot, so take its prefix first.
            if(plan.prefixBytes)Memory.mem_copy(m_current_map_view_of_file,state->backing+plan.prefixOffset,plan.prefixBytes);
            destination=state->backing+plan.physicalOffset;
            absolute+=plan.prefixBytes;
        }
    }
    const u32 plannedBytes = lengthToRead;
    const bool plannedSeek = reposition;
    const u32 plannedOffset = absolute - m_start_offset;
    u8* const windowDestination = destination;
    if (state && state->combined) update_partitioned_retention();
    if (!partitionedRetention && state==&streams[1] && state->combined)
        update_index_response(*state, m_file_size);
    if (state && (partitionedRetention || state->indexResponse) && lengthToRead) {
        u32 first, last;
        if (partitionedRetention)
            partitionedRetention->copy_edges(state==&streams[0],plannedOffset,plannedBytes,windowDestination,first,last);
        else if (state->packedIndexResponse)
            static_cast<PackedIndexResponseCache*>(state->indexResponse)->copy_edges(plannedOffset, plannedBytes, windowDestination, first, last);
        else
            static_cast<IndexResponseCache*>(state->indexResponse)->copy_edges(plannedOffset, plannedBytes, windowDestination, first, last);
        lengthToRead = last - first;
        absolute = m_start_offset + first;
        destination += first - plannedOffset;
        reposition = lengthToRead && state->devicePosition != first;
        state->edgeReadsSaved += lengthToRead == 0;
        state->edgeBytesSaved += plannedBytes - lengthToRead;
    } else if (state && state->edgeAttempted && lengthToRead) {
        // A former cache hit may have left the device cursor in an older window.
        reposition = reposition || state->devicePosition != plannedOffset;
    }
    if(reposition) {
        LONG high=0;
        const DWORD positioned=SetFilePointer(m_file_mapping_handle,absolute,&high,FILE_BEGIN);
        R_ASSERT2(positioned==absolute && high==0,"Xbox stream reader seek failed");
    }
    u32 done=0;
    while(done<lengthToRead) {
        DWORD received=0;
        const BOOL ok=ReadFile(m_file_mapping_handle,destination+done,lengthToRead-done,&received,NULL);
        R_ASSERT2(ok && received && received<=lengthToRead-done,"Xbox stream reader read failed");
        done+=received;
    }
    if(state) {
        if (lengthToRead) {
            const u32 first = absolute - m_start_offset;
            state->devicePosition = first + lengthToRead;
            if (partitionedRetention)
                partitionedRetention->remember(state==&streams[0],first,state->devicePosition,destination);
            else if (state->indexResponse && state->packedIndexResponse)
                static_cast<PackedIndexResponseCache*>(state->indexResponse)->remember(first, state->devicePosition, destination);
            else if (state->indexResponse)
                static_cast<IndexResponseCache*>(state->indexResponse)->remember(first, state->devicePosition, destination);
        }
        if(state->combined && plan.prefixBytes<length)
            Memory.mem_copy((u8*)m_current_map_view_of_file+plan.prefixBytes,windowDestination,length-plan.prefixBytes);
        LARGE_INTEGER ended;QueryPerformanceCounter(&ended);
        const u64 ticks=ended.QuadPart-started.QuadPart;
        fills+=lengthToRead!=0;fetched+=lengthToRead;seeks+=reposition;ioTicks+=ticks;
        // The existing group planner still validates its window reads. Global counts are device I/O.
        state->actualFills+=plannedBytes!=0;state->actualSeeks+=plannedSeek;state->actualBytes+=plannedBytes;
        totals[6]+=lengthToRead!=0;totals[7]+=reposition;totals[8]+=lengthToRead;totals[9]+=ticks;
        if (state->trace.active())
            state->trace.add(geometry_turn_step(),new_offset,length,state->hintedEnd,
                plannedOffset,plannedBytes,plannedSeek);
    }
    m_current_offset_from_start = new_offset;
    m_current_window_size = length;
    m_start_pointer = m_current_map_view_of_file;
    m_current_pointer = m_start_pointer;
}

void CStreamReader::advance(const int& offset)
{
    GeometryStream* extentState=lookup(this);
    if(extentState) {
        extentState->hintedEnd=extentState->nextSeekExtent;
        extentState->nextSeekExtent=0;
    }
    const __int64 target = static_cast<__int64>(tell()) + offset;
    R_ASSERT2(target >= 0 && target <= m_file_size,
        "Xbox stream reader seek outside file");
    if (target >= m_current_offset_from_start &&
        target <= static_cast<__int64>(m_current_offset_from_start) +
            m_current_window_size) {
        m_current_pointer = m_start_pointer +
            static_cast<u32>(target - m_current_offset_from_start);
    } else {
        GeometryStream* state=lookup(this);
        if(state && state->sparse) {
            // A seek need not fetch data. The following read supplies its actual length.
            state->begin=state->end=static_cast<u32>(target);
            m_current_offset_from_start=static_cast<u32>(target);
            m_current_window_size=0;
            m_current_pointer=m_start_pointer;
        } else {
            map(static_cast<u32>(target));
        }
    }
}

void CStreamReader::r(void* output, u32 size)
{
    const u32 position = tell();
    R_ASSERT2(size <= m_file_size - position && (output || !size),
        "Xbox stream reader read outside file");
    GeometryStream* extentState=lookup(this);
    if(extentState && extentState->hintedEnd<position+size)extentState->hintedEnd=position+size;
    u8* bytes = static_cast<u8*>(output);
    while (size) {
        u32 available = m_current_window_size -
            static_cast<u32>(m_current_pointer - m_start_pointer);
        if (!available) {
            if(!m_current_window_size) {
                GeometryStream* state=lookup(this);
                if(state && state->sparse) {
                    const u32 demand=size<m_window_size ? size : m_window_size;
                    const u32 rounded=(demand+4095u)&~4095u;
                    state->nextReadLimit=rounded<8192u ? 8192u : rounded;
                }
            }
            map(tell());
            available = m_current_window_size;
        }
        const u32 count = size < available ? size : available;
        Memory.mem_copy(bytes, m_current_pointer, count);
        bytes += count;
        m_current_pointer += count;
        size -= count;
    }
}

CStreamReader* CStreamReader::open_chunk(const u32& chunk_id)
{
    return open_chunk(chunk_id, m_window_size);
}

CStreamReader* CStreamReader::open_chunk(const u32& chunk_id, u32 max_window_size)
{
    if (!max_window_size) return 0;
    BOOL compressed = FALSE;
    const u32 size = find_chunk(chunk_id, &compressed);
    if (!size || compressed) return 0;
    const u32 payload = tell();
    if (payload > m_file_size || size > m_file_size - payload) return 0;
    CStreamReader* child = xr_new<CStreamReader>();
    const u32 window = max_window_size < m_window_size ? max_window_size : m_window_size;
    if (!child->construct_xbox(m_xbox_path, m_start_offset + payload,
        size, m_archive_size, window)) {
        xr_delete(child);
        return 0;
    }
    if(window==32768 && max_window_size==32768 && (chunk_id==9 || chunk_id==10) && size>1024*1024) {
        GeometryStream& state=streams[chunk_id-9];
        if(!state.owner) {
            // Each chunk reopens a dedicated handle. A concurrent validation view stays independent.
            state=GeometryStream(); state.owner=child; state.end=window;
            state.sparse=geometry_sparse_requested();
            state.filePosition=window;
            state.devicePosition=window;
            state.nextReadLimit=0;
            const bool retainVertex=chunk_id==9 && !state.sparse && geometry_keep_vertex_spans();
            state.storageBytes=retainVertex ? 128u*1024 : ChunkWindows::capacity;
            state.combined=retainVertex || (state.sparse && geometry_combined_reads());
            if(state.combined) {
                state.backing=(u8*)VirtualAlloc(NULL,state.storageBytes,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE);
                if(!state.backing){state.combined=false;++allocationFallbacks;}
            }
            state.windows.reset(window);
            const bool extended=retainVertex && state.combined;
            if (retainVertex)
                Msg("CORDON_VERTEX_SPANS active=%u bytes=%u",extended ? 1u : 0u,extended ? state.storageBytes : 0u);
            state.trace.start(chunk_id,size,window,state.sparse,state.combined,extended);
        }
    }
    return child;
}
#endif
