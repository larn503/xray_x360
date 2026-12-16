#pragma once

// Stores complete 512-byte sectors from reads already issued for this chunk.
// A request can reuse the ends of its range while the middle stays a single read.
struct IndexResponseCache {
    enum { sectorBytes = 512, pageBytes = 4096, pageSectors = pageBytes / sectorBytes };
    enum { slotCount = 512, directoryCount = 8192, noSlot = 0xffff };

    struct Slot {
        unsigned short page, newer, older;
        unsigned char sectors;
    };

    unsigned short directory[directoryCount];
    Slot slots[slotCount];
    unsigned short newest, oldest, used;
    unsigned char bytes[slotCount][pageBytes];

    void initialize() {
        memset(directory, 0xff, sizeof(directory));
        newest = oldest = noSlot;
        used = 0;
    }

    void detach(unsigned short index) {
        Slot& slot = slots[index];
        if (slot.newer == noSlot) newest = slot.older;
        else slots[slot.newer].older = slot.older;
        if (slot.older == noSlot) oldest = slot.newer;
        else slots[slot.older].newer = slot.newer;
    }

    void prepend(unsigned short index) {
        Slot& slot = slots[index];
        slot.newer = noSlot;
        slot.older = newest;
        if (newest == noSlot) oldest = index;
        else slots[newest].newer = index;
        newest = index;
    }

    void recent(unsigned short index) {
        if (index != newest) {
            detach(index);
            prepend(index);
        }
    }

    const unsigned char* find(unsigned int offset) {
        const unsigned int inPage = offset % pageBytes;
        const unsigned short index = directory[offset / pageBytes];
        if (index == noSlot || !(slots[index].sectors & (1u << (inPage / sectorBytes))))
            return 0;
        recent(index);
        return bytes[index] + inPage;
    }

    // The caller bounds the end of each span by the chunk size.
    void copy_edges(unsigned int offset, unsigned int length, unsigned char* target,
                    unsigned int& first, unsigned int& last) {
        first = offset;
        last = offset + length;
        while (first < last) {
            const unsigned char* cached = find(first);
            if (!cached) break;
            unsigned int count = sectorBytes - first % sectorBytes;
            if (count > last - first) count = last - first;
            memcpy(target + (first - offset), cached, count);
            first += count;
        }
        while (last > first) {
            const unsigned char* cached = find(last - 1);
            if (!cached) break;
            unsigned int count = (last - 1) % sectorBytes + 1;
            if (count > last - first) count = last - first;
            memcpy(target + (last - offset - count), cached - (count - 1), count);
            last -= count;
        }
    }

    void remember(unsigned int first, unsigned int last, const unsigned char* source) {
        const unsigned int begin = first;
        first += (sectorBytes - first % sectorBytes) % sectorBytes;
        for (; first < last && last - first >= sectorBytes; first += sectorBytes) {
            const unsigned int page = first / pageBytes;
            const unsigned int inPage = first % pageBytes;
            unsigned short& entry = directory[page];
            if (entry == noSlot) {
                unsigned short index;
                if (used < slotCount) index = used++;
                else {
                    index = oldest;
                    detach(index);
                    directory[slots[index].page] = noSlot;
                }
                entry = index;
                slots[index].page = static_cast<unsigned short>(page);
                slots[index].sectors = 0;
                prepend(index);
            } else {
                recent(entry);
            }
            memcpy(bytes[entry] + inPage, source + (first - begin), sectorBytes);
            slots[entry].sectors |= static_cast<unsigned char>(1u << (inPage / sectorBytes));
        }
    }
};
