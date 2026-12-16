#pragma once

// Only the Xbox R1 level owner includes this file. Each native payload byte
// has one disk slot even when several visuals reference the same range.
namespace prepared_geometry {
enum Mode { off, usb };
enum Kind { vertices, indices, kindCount };
enum {
    slotBytes = 16 * 1024, maxPages = 4096, maxSources = 128,
    windowCount = 16, payloadStart = 4 * slotBytes,
    formatMagic = 0x58524731, formatVersion = 2
};

struct Source {
    u32 firstPage, pages, units, stride, unitsPerPage;
};
struct DiskPage {
    u32 offset, bytes, checksum;
};
struct Header {
    u32 magic, version, identity, pages, length, directoryChecksum;
};
struct Order {
    u32 page, zone;
    bool operator<(const Order& other) const {
        return zone == other.zone ? page < other.page : zone < other.zone;
    }
};
struct Window {
    u32 base, lastUse;
};

typedef bool (*Cook)(Kind kind, u32 source, u32 first, u32 units, BYTE* output);

static Source streams[kindCount][maxSources];
static DiskPage directory[maxPages];
static Order order[maxPages];
static Window windows[windowCount];
static BYTE verifiedPages[(maxPages+7)/8];
static u32 sourceCount[kindCount], pageCount, fileLength, useTick;
static HANDLE file = INVALID_HANDLE_VALUE;
static BYTE* memory;
static const char* path;
static bool damaged;
static u64 diskReads, diskBytes, diskTicks, served, fallback, integrityChecks;

static const char* mode_name(Mode mode)
{
    switch (mode) {
    case usb: return "usb";
    default: return "off";
    }
}

static Mode requested()
{
    if (strstr(Core.Params, "-r1_prepared_usb")) return usb;
    return off;
}

static u32 mix(u32 previous, u32 value)
{
    return (previous ^ value) * 16777619u;
}

static u32 source_identity(CStreamReader& source, const CLocatorAPI::file* registered)
{
    if (registered && registered->vfs != u32(-1) && registered->crc)
        return mix(registered->crc, registered->size_real);

    // Loose overlays have no trusted directory CRC. Scan once at level load.
    BYTE* scratch = static_cast<BYTE*>(VirtualAlloc(NULL, slotBytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!scratch)
        return 0;
    const u32 saved = source.tell();
    source.seek(0);
    u32 identity = mix(2166136261u, source.length());
    while (source.elapsed()) {
        const u32 length = _min(u32(slotBytes), source.elapsed());
        source.r(scratch, length);
        identity = mix(identity, crc32(scratch, length));
    }
    source.seek(saved);
    VirtualFree(scratch, 0, MEM_RELEASE);
    return identity;
}

static bool add(Kind kind, u32 units, u32 stride)
{
    if (!units || !stride || stride > slotBytes || sourceCount[kind] == maxSources)
        return false;
    const u32 each = slotBytes / stride;
    const u32 pages = (units - 1) / each + 1;
    if (pages > maxPages - pageCount)
        return false;
    Source& source = streams[kind][sourceCount[kind]++];
    source.firstPage = pageCount;
    source.pages = pages;
    source.units = units;
    source.stride = stride;
    source.unitsPerPage = each;
    for (u32 local = 0; local < pages; ++local) {
        const u32 page = pageCount++;
        order[page].page = page;
        order[page].zone = u32(-1);
        directory[page].bytes = _min(each, units - local * each) * stride;
    }
    return true;
}

static void place_range(Kind kind, u32 id, u32 first, u32 units, u32 zone)
{
    if (id >= sourceCount[kind])
        return;
    const Source& source = streams[kind][id];
    if (!units || first >= source.units || units > source.units-first)
        return;
    const u32 begin = first / source.unitsPerPage;
    const u32 end = (first + units - 1) / source.unitsPerPage;
    for (u32 i = begin; i <= end; ++i) {
        Order& entry = order[source.firstPage+i];
        entry.zone = _min(entry.zone, zone);
    }
}

static bool seek(HANDLE handle, u32 offset)
{
    return SetFilePointer(handle, LONG(offset), NULL, FILE_BEGIN) == offset;
}

static bool read_exact(HANDLE handle, void* target, u32 bytes)
{
    DWORD actual = 0;
    return ReadFile(handle, target, bytes, &actual, NULL) && actual == bytes;
}

static bool write_exact(HANDLE handle, const void* data, u32 bytes)
{
    DWORD actual = 0;
    return WriteFile(handle, data, bytes, &actual, NULL) && actual == bytes;
}

static bool ready()
{
    return file != INVALID_HANDLE_VALUE && !damaged;
}

#include "prepared_geometry_history_xbox.h"
#include "prepared_geometry_prefetch_xbox.h"

static void read_sample(u64* out)
{
    out[0] = diskReads;
    out[1] = diskBytes;
    out[2] = diskTicks;
    out[3] = served;
    out[4] = batch.reads;
    out[5] = batch.readBytes;
    out[6] = batch.used;
    out[7] = historyHits;
}

static void release_file()
{
    if (file != INVALID_HANDLE_VALUE)
        CloseHandle(file);
    if (damaged && path)
        DeleteFileA(path);
    file = INVALID_HANDLE_VALUE;
    damaged = false;
    path = NULL;
}

static void close()
{
    batch_close();
    history_close();
    if (memory) {
        Msg("R1_PREPARED_TOTAL pages=%u bytes=%u ram=%u metadata=%u reads=%I64u read_bytes=%I64u "
            "read_ticks=%I64u served=%I64u fallback=%I64u checks=%I64u damaged=%u",
            pageCount, fileLength, windowCount*slotBytes,
            unsigned(sizeof(streams)+sizeof(directory)+sizeof(order)+sizeof(windows)+sizeof(verifiedPages)),
            diskReads, diskBytes, diskTicks,
            served, fallback, integrityChecks, unsigned(damaged));
        VirtualFree(memory, 0, MEM_RELEASE);
        memory = NULL;
    }
    release_file();
    pageCount = fileLength = sourceCount[vertices] = sourceCount[indices] = useTick = 0;
    diskReads = diskBytes = diskTicks = served = fallback = integrityChecks = 0;
}

static bool validate(u32 identity)
{
    Header header;
    if (!read_exact(file, &header, sizeof(header)) ||
        header.magic != formatMagic || header.version != formatVersion ||
        header.identity != identity || header.pages != pageCount ||
        header.length != fileLength || GetFileSize(file, NULL) != fileLength)
        return false;
    const u32 bytes = pageCount * sizeof(DiskPage);
    DiskPage* disk = reinterpret_cast<DiskPage*>(memory);
    if (!read_exact(file, disk, bytes) || crc32(disk, bytes) != header.directoryChecksum)
        return false;
    for (u32 i = 0; i < pageCount; ++i) {
        if (directory[i].bytes != disk[i].bytes || directory[i].offset != disk[i].offset)
            return false;
        directory[i].checksum = disk[i].checksum;
    }
    return true;
}

static bool generate(u32 identity, Cook cook)
{
    // Only a complete payload and directory receive a valid header. An
    // interrupted generation is rejected at the very next load.
    file = CreateFileA(path, GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ, NULL,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return false;
    memset(memory, 0, payloadStart);
    if (!write_exact(file, memory, payloadStart))
        return false;
    for (u32 rank = 0; rank < pageCount; ++rank) {
        const u32 page = order[rank].page;
        bool found = false;
        for (u32 kind = 0; kind < kindCount && !found; ++kind) {
            for (u32 id = 0; id < sourceCount[kind]; ++id) {
                const Source& source = streams[kind][id];
                if (page < source.firstPage || page - source.firstPage >= source.pages)
                    continue;
                const u32 bytes = directory[page].bytes;
                const u32 first = (page-source.firstPage) * source.unitsPerPage;
                if (!cook(Kind(kind), id, first, bytes/source.stride, memory))
                    return false;
                memset(memory+bytes, 0, slotBytes-bytes);
                directory[page].checksum = crc32(memory, bytes);
                found = true;
                break;
            }
        }
        if (!found || !write_exact(file, memory, slotBytes))
            return false;
    }
    const u32 bytes = pageCount * sizeof(DiskPage);
    Header header = {formatMagic, formatVersion, identity, pageCount, fileLength, crc32(directory, bytes)};
    if (!seek(file, sizeof(Header)) || !write_exact(file, directory, bytes) || !FlushFileBuffers(file))
        return false;
    return seek(file, 0) && write_exact(file, &header, sizeof(header)) && FlushFileBuffers(file);
}

static bool open_file(u32 identity, Cook cook, bool& existing)
{
    file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    existing = false;
    if (file != INVALID_HANDLE_VALUE) {
        existing = validate(identity);
        if (!existing) {
            Msg("R1_PREPARED_REJECT reason=header_directory_or_size");
            CloseHandle(file);
            file = INVALID_HANDLE_VALUE;
        }
    }
    if (existing)
        return true;
    if (generate(identity, cook)) {
        CloseHandle(file);
        // Keep the session handle read-only after publishing the cache.
        file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (file != INVALID_HANDLE_VALUE)
            return true;
        damaged = true;
    }
    Msg("R1_PREPARED_FAILURE stage=create error=%u", unsigned(GetLastError()));
    damaged = damaged || file != INVALID_HANDLE_VALUE;
    return false;
}

static bool open(Mode mode, u32 identity, Cook cook)
{
    if (!identity || !pageCount || !sourceCount[vertices] || !sourceCount[indices])
        return false;
    path = "game:\\data\\r1_cordon_prepared.cache";

    memory = static_cast<BYTE*>(VirtualAlloc(NULL, windowCount * slotBytes,
        MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE));
    if (!memory)
        return false;
    fileLength = payloadStart + pageCount*slotBytes;
    std::sort(order, order+pageCount);
    for (u32 i = 0; i < pageCount; ++i) {
        DiskPage& entry = directory[order[i].page];
        entry.offset = payloadStart + i*slotBytes;
        identity = mix(mix(identity, entry.offset), entry.bytes);
    }
    LARGE_INTEGER begin, end;
    QueryPerformanceCounter(&begin);
    bool existing = false;
    if (!open_file(identity, cook, existing))
        return false;
    QueryPerformanceCounter(&end);
    for (u32 i = 0; i < windowCount; ++i) {
        windows[i].base = u32(-1);
        windows[i].lastUse = 0;
    }
    memset(verifiedPages, 0, sizeof(verifiedPages));
    Msg("R1_PREPARED_READY requested=%s storage=%s action=%s pages=%u bytes=%u ticks=%I64u",
        mode_name(mode), "usb", existing ? "reuse" : "build",
        pageCount, fileLength, u64(end.QuadPart-begin.QuadPart));
    batch_open();
    history_open();
    return true;
}

static bool verify_page(u32 pageIndex, const BYTE* data)
{
    // Check the first read through either read-only handle.
    BYTE& verified = verifiedPages[pageIndex/8];
    const BYTE bit = BYTE(1u << (pageIndex%8));
    if (verified & bit)
        return true;
    ++integrityChecks;
    const DiskPage& page = directory[pageIndex];
    if (crc32(data, page.bytes) != page.checksum)
        return false;
    verified |= bit;
    return true;
}

static const BYTE* disk_page(u32 pageIndex)
{
    const DiskPage& page = directory[pageIndex];
    const u32 base = page.offset;
    if (const BYTE* retained = history_read(base))
        return retained;
    if (const BYTE* prefetched = batch_page(base))
        return verify_page(pageIndex, prefetched) ? prefetched : NULL;
    u32 index = 0;
    for (u32 i=0; i<windowCount; ++i) {
        if (windows[i].base == base) {
            index = i;
            break;
        }
        if (windows[i].lastUse < windows[index].lastUse)
            index = i;
    }
    Window& window = windows[index];
    BYTE* data = memory+index*slotBytes;
    if (window.base != base) {
        LARGE_INTEGER begin, end;
        QueryPerformanceCounter(&begin);
        if (!seek(file, base) || !read_exact(file, data, slotBytes))
            return NULL;
        QueryPerformanceCounter(&end);
        ++diskReads;
        diskBytes += slotBytes;
        diskTicks += end.QuadPart-begin.QuadPart;
        if (!verify_page(pageIndex, data))
            return NULL;
        window.base = base;
    }
    window.lastUse = ++useTick;
    return data;
}

static bool read_adjacent_demand(u32 first, u32 last)
{
    if (!batch.thread || first >= last)
        return true;
    const u32 base = directory[first].offset;
    u32 pages = 0;
    while (pages < pagesPerBatch && first+pages <= last) {
        const u32 offset = directory[first+pages].offset;
        if (offset != base + pages*slotBytes || demand_cached(offset) || batch_cached(offset) || history_find(offset))
            break;
        ++pages;
    }
    if (pages < 2)
        return true;
    const u32 bytes = pages*slotBytes;
    LARGE_INTEGER begin, end;
    QueryPerformanceCounter(&begin);
    if (!seek(file, base) || !read_exact(file, batch.demandScratch, bytes))
        return false;
    QueryPerformanceCounter(&end);
    ++diskReads;
    diskBytes += bytes;
    diskTicks += end.QuadPart-begin.QuadPart;
    ++batch.fusedReads;
    batch.fusedPages += pages;
    for (u32 page = 0; page < pages; ++page) {
        const BYTE* input = batch.demandScratch + page*slotBytes;
        if (!verify_page(first+page, input))
            return false;
        u32 victim = 0;
        for (u32 i = 1; i < windowCount; ++i)
            if (windows[i].lastUse < windows[victim].lastUse)
                victim = i;
        CopyMemory(memory+victim*slotBytes, input, slotBytes);
        windows[victim].base = base+page*slotBytes;
        windows[victim].lastUse = ++useTick;
    }
    return true;
}

static bool read(Kind kind, u32 id, u32 first, u32 units, BYTE* output)
{
    if (!ready() || id >= sourceCount[kind])
        return false;
    const Source& source=streams[kind][id];
    if (first > source.units || units > source.units-first)
        return false;
    const u32 lastPage = units ? source.firstPage + (first+units-1)/source.unitsPerPage : 0;
    while (units) {
        const u32 inPage=first % source.unitsPerPage;
        const u32 page = source.firstPage+first/source.unitsPerPage;
        const BYTE* data = read_adjacent_demand(page, lastPage) ? disk_page(page) : NULL;
        if (!data) {
            ++fallback;
            damaged = true;
            Msg("R1_PREPARED_FAILURE stage=read reason=payload_or_io");
            return false;
        }
        const u32 count=_min(units, source.unitsPerPage-inPage);
        const u32 bytes=count*source.stride;
        CopyMemory(output, data+inPage*source.stride, bytes);
        history_remember(page, data);
        first += count;
        units -= count;
        output += bytes;
    }
    ++served;
    return true;
}
}
