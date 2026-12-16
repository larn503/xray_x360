// Non-owning shortcuts to stable map nodes. The two maps own every value.
// Clear these slots before the maps are cleared at level unload.
template<class Key,class Value>
struct DrawLookup {
    enum { capacity=2048 };
    struct Slot { Key key; unsigned part; Value* value; };
    Slot slots[capacity];
    unsigned calls,hits;

    template<class Map>
    Value& get(Map& owner,Key key,unsigned part,unsigned hash) {
        Slot& slot=slots[hash & (capacity-1)];
        ++calls;
        if (slot.value && slot.key==key && slot.part==part) {
            ++hits;
            return *slot.value;
        }
        Value& value=owner[std::make_pair(key,part)];
        slot.key=key;
        slot.part=part;
        slot.value=&value;
        return value;
    }
    void clear() { ZeroMemory(slots,sizeof(slots));calls=hits=0; }
};
