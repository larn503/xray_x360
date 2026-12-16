// Read-only census of VM reservations containing known live objects. A shared
// reservation is counted once, even if hundreds of objects occupy it.
#include <malloc.h>
namespace heap_regions {
    struct Reservation { DWORD base; u64 committed; };
    enum { capacity = 256 };
    struct History { Reservation previous[capacity]; unsigned count; };
    static History manual, automatic;

    static bool region(DWORD address, MEMORY_BASIC_INFORMATION& info) {
        return VirtualQuery(reinterpret_cast<const void*>(address), &info, sizeof(info)) == sizeof(info)
            && DWORD(info.BaseAddress) <= address
            && u64(DWORD(info.BaseAddress)) + info.RegionSize > address;
    }

    static bool committed_bytes(DWORD base, u64& total) {
        u64 address = base;
        total = 0;
        while (address < (1ull << 32)) {
            MEMORY_BASIC_INFORMATION info;
            if (!region(DWORD(address), info)) return false;
            if (info.State == MEM_FREE || DWORD(info.AllocationBase) != base) return address > base;
            const u64 end = u64(DWORD(info.BaseAddress)) + info.RegionSize;
            if (end > (1ull << 32)) return false;
            if (info.State == MEM_COMMIT) total += end - address;
            else if (info.State != MEM_RESERVE) return false;
            address = end;
        }
        return true;
    }

    static void anchor(const void* ptr, Reservation* current, unsigned& count, unsigned& errors) {
        MEMORY_BASIC_INFORMATION info;
        if (!ptr || !region(DWORD(ptr), info) || info.State != MEM_COMMIT || !info.AllocationBase) {
            ++errors;
            return;
        }
        const DWORD base = DWORD(info.AllocationBase);
        for (unsigned i = 0; i < count; ++i)
            if (current[i].base == base) return;
        if (count == capacity || !committed_bytes(base, current[count].committed)) {
            ++errors;
            return;
        }
        current[count++].base = base;
    }

    static bool calibration() {
        const DWORD page = 65536; // calibration stride, a multiple of the system page
        BYTE* base = (BYTE*)VirtualAlloc(NULL, 16 * page, MEM_RESERVE, PAGE_READWRITE);
        if (!base) return false;
        u64 empty = 0, filled = 0, after = 0;
        const bool ok = committed_bytes(DWORD(base), empty) && empty == 0
            && VirtualAlloc(base + 2 * page, 2 * page, MEM_COMMIT, PAGE_READWRITE) == base + 2 * page
            && VirtualAlloc(base + 8 * page, page, MEM_COMMIT, PAGE_READWRITE) == base + 8 * page
            && committed_bytes(DWORD(base), filled) && filled == 3 * page
            && VirtualFree(base + 2 * page, 2 * page, MEM_DECOMMIT)
            && committed_bytes(DWORD(base), after) && after == page;
        const BOOL released = VirtualFree(base, 0, MEM_RELEASE);
        return ok && released;
    }

    static void format(CLevel& level, History& history, char (&row)[320]) {
        Reservation current[capacity];
        const Reservation* previous = history.previous;
        const unsigned previous_count = history.count;
        LARGE_INTEGER start, end, hz;
        QueryPerformanceFrequency(&hz);
        QueryPerformanceCounter(&start);
        unsigned count = 0, errors = 0, shared = 0;
        const unsigned clients = level.Objects.o_count();
        anchor(reinterpret_cast<void*>(_get_heap_handle()), current, count, errors);
        for (unsigned n = 0; n < clients; ++n)
            anchor(level.Objects.o_get_by_iterator(n), current, count, errors);
        u64 total = 0, added = 0, lost = 0;
        __int64 delta = 0;
        for (unsigned i = 0; i < count; ++i) {
            total += current[i].committed;
            unsigned j = 0;
            while (j < previous_count && previous[j].base != current[i].base) ++j;
            if (j == previous_count) added += current[i].committed;
            else {
                ++shared;
                delta += __int64(current[i].committed) - __int64(previous[j].committed);
            }
        }
        for (unsigned j = 0; j < previous_count; ++j) {
            unsigned i = 0;
            while (i < count && current[i].base != previous[j].base) ++i;
            if (i == count) lost += previous[j].committed;
        }
        // Never use an incomplete observation as the reference for the next one.
        if (!errors) {
            memcpy(history.previous, current, count * sizeof(Reservation));
            history.count = count;
        }
        QueryPerformanceCounter(&end);
        sprintf_s(row, sizeof(row),
            "vm_anchors=%u vm_segments=%u vm_shared=%u vm_committed=%I64u vm_shared_delta=%I64d "
            "vm_added=%I64u vm_lost=%I64u vm_errors=%u vm_us=%I64d",
            clients + 1, count, shared, total, delta, added, lost, errors,
            (end.QuadPart - start.QuadPart) * 1000000 / hz.QuadPart);
    }
}
