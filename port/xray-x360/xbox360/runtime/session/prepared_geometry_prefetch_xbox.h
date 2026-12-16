// Included by prepared_geometry_xbox.h inside its Xbox-only namespace.
// Only the render owner publishes windows. The worker has its own file
// pointer and writes into one staging buffer, never into a published window.
enum {
    pagesPerBatch = 4,
    batchBytes = slotBytes * pagesPerBatch,
    batchWindows = 16,
    wantedLimit = 32,
    batchStackBytes = 64 * 1024
};

struct BatchWindow {
    u32 base, lastUse, mask, used;
    BYTE* data;
};
struct WantedBatch {
    u32 base, mask;
};
struct BatchWorker {
    HANDLE reader, wake, done, thread;
    BYTE *allocation, *scratch, *demandScratch;
    LONG stopping;
    bool pending, ok, failed;
    u32 base, offset, bytes, mask;
    u64 ticks;
    BatchWindow windows[batchWindows];
    WantedBatch wanted[wantedLimit];
    BYTE offered[maxPages/pagesPerBatch];
    u32 wantedCount;
    u64 reads, readBytes, used, errors, fusedReads, fusedPages;
};
static BatchWorker batch;

static DWORD WINAPI batch_worker(void*)
{
    while (WaitForSingleObject(batch.wake, INFINITE) == WAIT_OBJECT_0) {
        if (InterlockedCompareExchange(&batch.stopping, 0, 0))
            break;
        LARGE_INTEGER begin, end;
        QueryPerformanceCounter(&begin);
        batch.ok = seek(batch.reader, batch.base+batch.offset) &&
            read_exact(batch.reader, batch.scratch+batch.offset, batch.bytes);
        QueryPerformanceCounter(&end);
        batch.ticks = end.QuadPart - begin.QuadPart;
        SetEvent(batch.done);
    }
    return 0;
}

static void batch_publish()
{
    if (!batch.pending || WaitForSingleObject(batch.done, 0) != WAIT_OBJECT_0)
        return;
    batch.pending = false;
    if (!batch.ok) {
        ++batch.errors;
        batch.failed = true;
        Msg("R1_PREPARED_BATCH_FAILURE stage=read");
        return;
    }
    ++batch.reads;
    batch.readBytes += batch.bytes;
    ++diskReads;
    diskBytes += batch.bytes;
    diskTicks += batch.ticks;
    u32 victim = 0;
    for (u32 i = 1; i < batchWindows; ++i)
        if (batch.windows[i].lastUse < batch.windows[victim].lastUse)
            victim = i;
    BatchWindow& window = batch.windows[victim];
    std::swap(batch.scratch, window.data);
    window.base = batch.base;
    window.lastUse = ++useTick;
    window.mask = batch.mask;
    window.used = 0;
}

static void batch_close()
{
    if (batch.thread) {
        InterlockedExchange(&batch.stopping, 1);
        SetEvent(batch.wake);
        WaitForSingleObject(batch.thread, INFINITE);
        batch_publish();
        CloseHandle(batch.thread);
        Msg("R1_PREPARED_BATCH_TOTAL reads=%I64u bytes=%I64u used_pages=%I64u errors=%I64u "
            "fused_reads=%I64u fused_pages=%I64u",
            batch.reads, batch.readBytes, batch.used, batch.errors, batch.fusedReads, batch.fusedPages);
    }
    if (batch.wake) CloseHandle(batch.wake);
    if (batch.done) CloseHandle(batch.done);
    if (batch.reader && batch.reader != INVALID_HANDLE_VALUE) CloseHandle(batch.reader);
    if (batch.allocation) VirtualFree(batch.allocation, 0, MEM_RELEASE);
    memset(&batch, 0, sizeof(batch));
}

static void batch_open()
{
    if (!strstr(Core.Params, "-r1_prepared_spatial_batch"))
        return;
    batch.reader = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    batch.allocation = static_cast<BYTE*>(VirtualAlloc(NULL, (batchWindows+2)*batchBytes,
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    batch.wake = CreateEvent(NULL, FALSE, FALSE, NULL);
    batch.done = CreateEvent(NULL, FALSE, FALSE, NULL);
    if (batch.reader != INVALID_HANDLE_VALUE && batch.allocation && batch.wake && batch.done) {
        for (u32 i = 0; i < batchWindows; ++i) {
            batch.windows[i].base = u32(-1);
            batch.windows[i].data = batch.allocation + i*batchBytes;
        }
        batch.scratch = batch.allocation + batchWindows*batchBytes;
        batch.demandScratch = batch.scratch + batchBytes;
        batch.thread = CreateThread(NULL, batchStackBytes, batch_worker, NULL, 0, NULL);
    }
    if (!batch.thread) {
        Msg("R1_PREPARED_BATCH_FAILURE stage=open");
        batch_close();
        return;
    }
    SetThreadPriority(batch.thread, THREAD_PRIORITY_BELOW_NORMAL);
    Msg("R1_PREPARED_BATCH_OPEN bytes=%u windows=%u ram=%u stack=%u",
        unsigned(batchBytes), unsigned(batchWindows), unsigned((batchWindows+2)*batchBytes), unsigned(batchStackBytes));
}

static u32 batch_base(u32 offset)
{
    return payloadStart + (offset-payloadStart) / batchBytes * batchBytes;
}

static BatchWindow* batch_find(u32 base)
{
    for (u32 i = 0; i < batchWindows; ++i)
        if (batch.windows[i].base == base)
            return &batch.windows[i];
    return NULL;
}

static bool batch_begin()
{
    if (!batch.thread || !ready())
        return false;
    batch_publish();
    batch.wantedCount = 0;
    return !batch.pending && !batch.failed;
}

static void batch_zone_changed()
{
    if (batch.thread)
        memset(batch.offered, 0, sizeof(batch.offered));
}

static bool demand_cached(u32 offset)
{
    for (u32 i = 0; i < windowCount; ++i)
        if (windows[i].base == offset)
            return true;
    return false;
}

static void batch_offer(Kind kind, u32 id, u32 first, u32 units)
{
    if (id >= sourceCount[kind])
        return;
    const Source& source = streams[kind][id];
    if (!units || first >= source.units || units > source.units-first)
        return;
    const u32 firstPage = first / source.unitsPerPage;
    const u32 lastPage = (first + units - 1) / source.unitsPerPage;
    for (u32 i = firstPage; i <= lastPage; ++i) {
        const u32 offset = directory[source.firstPage+i].offset;
        const u32 base = batch_base(offset);
        const u32 bit = 1u << ((offset-base)/slotBytes);
        if (batch_find(base) || demand_cached(offset) || history_find(offset) ||
            (batch.offered[(base-payloadStart)/batchBytes] & bit))
            continue;
        u32 at = 0;
        for (; at < batch.wantedCount && batch.wanted[at].base != base; ++at) {}
        if (at == batch.wantedCount) {
            if (at == wantedLimit)
                continue;
            batch.wanted[at].base = base;
            batch.wanted[at].mask = 0;
            ++batch.wantedCount;
        }
        batch.wanted[at].mask |= bit;
    }
}

static void batch_submit()
{
    for (u32 i = 0; i < batch.wantedCount; ++i) {
        const WantedBatch& wanted = batch.wanted[i];
        for (u32 page = 0; page+1 < pagesPerBatch; ++page) {
            // Read only a contiguous set of needed pages. Holes remain
            // available to the ordinary demand path.
            u32 end = page;
            while (end < pagesPerBatch && (wanted.mask & (1u << end)))
                ++end;
            if (end-page < 2)
                continue;
            batch.base = wanted.base;
            batch.offset = page*slotBytes;
            batch.bytes = (end-page)*slotBytes;
            batch.mask = ((1u << end)-1) & ~((1u << page)-1);
            batch.pending = SetEvent(batch.wake) != FALSE;
            if (batch.pending)
                batch.offered[(wanted.base-payloadStart)/batchBytes] |= BYTE(batch.mask);
            return;
        }
    }
}

static const BYTE* batch_page(u32 offset)
{
    if (!batch.thread)
        return NULL;
    const u32 base = batch_base(offset);
    BatchWindow* window = batch_find(base);
    const u32 bit = 1u << ((offset-base)/slotBytes);
    if (!window || !(window->mask & bit))
        return NULL;
    window->lastUse = ++useTick;
    if (!(window->used & bit)) {
        window->used |= bit;
        ++batch.used;
    }
    return window->data + offset-base;
}

static bool batch_cached(u32 offset)
{
    const u32 base = batch_base(offset);
    const BatchWindow* window = batch_find(base);
    return window && (window->mask & (1u << ((offset-base)/slotBytes)));
}
