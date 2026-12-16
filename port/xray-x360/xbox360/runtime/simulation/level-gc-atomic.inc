namespace level_gc_atomic {
    enum { Count = 8 };
    bool enabled;
    struct Sample {
        u64 ticks[Count], total;
        unsigned frame;
    };
    Sample sum, peak;
    unsigned calls;

    void reset()
    {
        ZeroMemory(&sum,sizeof(sum));
        ZeroMemory(&peak,sizeof(peak));
        calls = 0;
    }

    template <typename Recorder>
    void print(LPCSTR window, Recorder record)
    {
        record("XCEL_LUA_ATOMIC phase=%s calls=%u frame=%u ticks=%I64u peak=%I64u\n",
            window,calls,peak.frame,sum.total,peak.total);
        static const LPCSTR names[Count] = {"upvalues","barrier","weak_remark","gray_again",
            "finalizer_scan","preserve","weak_clear","transition"};
        for (unsigned i=0; i<Count; ++i)
            record("XCEL_LUA_ATOMIC_PART phase=%s part=%s ticks=%I64u peak_event=%I64u\n",
                window,names[i],sum.ticks[i],peak.ticks[i]);
    }
}
