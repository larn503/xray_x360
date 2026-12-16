#pragma once
#include "../render/index_response_cache.h"
#include "../render/index_sector_codec.h"

// Each sector uses one packed cell or two independently allocated raw cells.
// Pages retain the same eviction and contiguous edge-read semantics as the raw cache.
struct PackedIndexResponseCache {
    enum { sectorBytes = 512, cellBytes = 256, pageBytes = 4096, sectorsPerPage = 8 };
    enum { directoryCount = 8192, pageCount = 1024, none = 0xffff, compressed = 0x8000 };
    typedef unsigned short Key;
    typedef unsigned char Byte;

    struct Sector {
        Key first, tail;
    };
    struct Page {
        Key number, newer, older, mask;
        Sector sectors[sectorsPerPage];
    };
    struct Metadata {
        Key directory[directoryCount];
        Page pages[pageCount];
        Key newest, oldest, freePage, freeCell, freeCells;
        unsigned packedStores, rawStores, evictions;
    } state;

    enum { cellCount = (sizeof(IndexResponseCache) - sizeof(Metadata)) / cellBytes };
    static_assert(cellCount > 2 * sectorsPerPage && cellCount < compressed, "Invalid index cache cell count");
    Byte cells[cellCount][cellBytes];

    void initialize() {
        memset(state.directory, 0xff, sizeof(state.directory));
        state.newest = state.oldest = none;
        state.freePage = state.freeCell = 0;
        state.freeCells = cellCount;
        state.packedStores = state.rawStores = state.evictions = 0;
        for (unsigned i = 0; i < pageCount; ++i)
            state.pages[i].older = static_cast<Key>(i + 1 < pageCount ? i + 1 : none);
        for (unsigned i = 0; i < cellCount; ++i)
            link_cell(static_cast<Key>(i), static_cast<Key>(i + 1 < cellCount ? i + 1 : none));
    }

    void copy_edges(unsigned offset, unsigned length, Byte* target, unsigned& first, unsigned& last) {
        first = offset;
        last = offset + length;
        while (first < last) {
            unsigned count = sectorBytes - first % sectorBytes;
            if (count > last - first) count = last - first;
            if (!copy(first, count, target + (first - offset))) break;
            first += count;
        }
        while (last > first) {
            unsigned count = (last - 1) % sectorBytes + 1;
            if (count > last - first) count = last - first;
            if (!copy(last - count, count, target + (last - offset - count))) break;
            last -= count;
        }
    }

    void remember(unsigned first, unsigned last, const Byte* source) {
        const unsigned start = first;
        first += (sectorBytes - first % sectorBytes) % sectorBytes;
        for (; first < last && last - first >= sectorBytes; first += sectorBytes) {
            const unsigned number = first / pageBytes;
            const unsigned slot = first % pageBytes / sectorBytes;
            const Key mask = static_cast<Key>(1u << slot);
            const Key page = claim_page(number);
            Page& entry = state.pages[page];
            if (entry.mask & mask) continue;

            Byte encoded[cellBytes];
            const Byte* raw = source + (first - start);
            const unsigned length = index_sector::encode_blocks(raw, encoded, cellBytes);
            while (state.freeCells < (length ? 1u : 2u)) evict_oldest();

            Sector& sector = entry.sectors[slot];
            sector.first = take_cell();
            if (length) {
                memcpy(cells[sector.first], encoded, length);
                sector.tail = static_cast<Key>(compressed | length);
                ++state.packedStores;
            } else {
                sector.tail = take_cell();
                memcpy(cells[sector.first], raw, cellBytes);
                memcpy(cells[sector.tail], raw + cellBytes, cellBytes);
                ++state.rawStores;
            }
            entry.mask |= mask;
        }
    }

private:
    void link_cell(Key cell, Key next) { memcpy(cells[cell], &next, sizeof(next)); }

    Key take_cell() {
        const Key cell = state.freeCell;
        memcpy(&state.freeCell, cells[cell], sizeof(state.freeCell));
        --state.freeCells;
        return cell;
    }

    void release_cell(Key cell) {
        link_cell(cell, state.freeCell);
        state.freeCell = cell;
        ++state.freeCells;
    }

    void detach(Key index) {
        const Page& page = state.pages[index];
        if (page.newer == none) state.newest = page.older;
        else state.pages[page.newer].older = page.older;
        if (page.older == none) state.oldest = page.newer;
        else state.pages[page.older].newer = page.newer;
    }

    void prepend(Key index) {
        Page& page = state.pages[index];
        page.newer = none;
        page.older = state.newest;
        if (state.newest == none) state.oldest = index;
        else state.pages[state.newest].newer = index;
        state.newest = index;
    }

    void recent(Key index) {
        if (index != state.newest) {
            detach(index);
            prepend(index);
        }
    }

    void evict_oldest() {
        const Key index = state.oldest;
        Page& page = state.pages[index];
        detach(index);
        state.directory[page.number] = none;
        for (unsigned i = 0; i < sectorsPerPage; ++i) {
            if (!(page.mask & (1u << i))) continue;
            const Sector& sector = page.sectors[i];
            release_cell(sector.first);
            if (!(sector.tail & compressed)) release_cell(sector.tail);
        }
        page.older = state.freePage;
        state.freePage = index;
        ++state.evictions;
    }

    Key claim_page(unsigned number) {
        Key& index = state.directory[number];
        if (index != none) {
            recent(index);
            return index;
        }
        if (state.freePage == none) evict_oldest();
        index = state.freePage;
        Page& page = state.pages[index];
        state.freePage = page.older;
        page.number = static_cast<Key>(number);
        page.mask = 0;
        prepend(index);
        return index;
    }

    bool copy(unsigned offset, unsigned length, Byte* target) {
        const Key page = state.directory[offset / pageBytes];
        const unsigned slot = offset % pageBytes / sectorBytes;
        if (page == none || !(state.pages[page].mask & (1u << slot))) return false;
        const Sector& sector = state.pages[page].sectors[slot];
        unsigned begin = offset % sectorBytes;
        if (sector.tail & compressed) {
            Byte decoded[sectorBytes];
            if (!index_sector::decode_blocks(cells[sector.first], sector.tail & ~compressed, decoded)) return false;
            memcpy(target, decoded + begin, length);
        } else {
            if (begin < cellBytes) {
                unsigned count = cellBytes - begin;
                if (count > length) count = length;
                memcpy(target, cells[sector.first] + begin, count);
                begin += count;
                target += count;
                length -= count;
            }
            if (length) memcpy(target, cells[sector.tail] + begin - cellBytes, length);
        }
        recent(page);
        return true;
    }
};

static_assert(sizeof(PackedIndexResponseCache) <= sizeof(IndexResponseCache), "Index cache exceeds existing allocation");
