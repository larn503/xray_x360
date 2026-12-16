// Shared only by the fixed-eye diagnostics and the native Lua mark callbacks.
namespace level_gc_mark {
    enum { Groups = 4 };
    struct Mark {
        u64 ticks;
        u32 kind, first, second;
    };
    struct Request {
        Mark mark;
        u64 max_slice;
        u32 slices, marks, max_slice_marks;
    };
    struct Group {
        u64 ticks;
        Mark peak;
        u32 calls, frame;
    };
    Group groups[Groups];

    void reset()
    {
        ZeroMemory(groups,sizeof(groups));
    }

    template <typename Recorder>
    void print(LPCSTR phase, Recorder record)
    {
        static const LPCSTR names[Groups] = {"table","closure","thread","prototype"};
        for (unsigned i=0; i<Groups; ++i) {
            const Group& group = groups[i];
            record("XCEL_LUA_MARK_KIND phase=%s kind=%s group=%u calls=%u ticks=%I64u max=%I64u frame=%u first=%u second=%u\n",
                phase,names[i],i,group.calls,group.ticks,group.peak.ticks,group.frame,group.peak.first,group.peak.second);
        }
    }
}
