#pragma once

// The R1 source list only appends until level unload. New sources invalidate
// cached misses via sourceCount. Slots contain numeric IDs, never owning refs.
template <typename Handle>
struct SourceLookup {
    struct Slot {
        Handle handle;
        unsigned sourceCount;
        unsigned id;
    };
    Slot slots[128];
    bool enabled;
    unsigned calls, scans, comparisons;

    void begin(bool useCache) {
        ZeroMemory(slots,sizeof(slots));
        calls=scans=comparisons=0;
        enabled=useCache;
    }

    template <typename Source>
    unsigned find(const Source* sources,unsigned count,Handle handle) {
        ++calls;
        const ULONG_PTR address=reinterpret_cast<ULONG_PTR>(handle);
        Slot& slot=slots[((address>>4) ^ (address>>11) ^ (address>>18)) & 127];
        if(enabled && slot.handle==handle && slot.sourceCount==count)
            return slot.id;

        ++scans;
        unsigned id=0;
        while(id<count && sources[id].identity!=handle)
            ++id;
        comparisons+=id+(id<count ? 1u : 0u);
        if(enabled) {
            slot.handle=handle;
            slot.sourceCount=count;
            slot.id=id;
        }
        return id;
    }
};
