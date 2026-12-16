namespace sound_lookup {
namespace {
    volatile LONG traceThread, sessionThread;
    volatile LONG auditChecks, auditMismatch;
    Frame frame, session;

    u64 read_counter()
    {
        LARGE_INTEGER value;
        QueryPerformanceCounter(&value);
        return value.QuadPart;
    }

    void record(Frame& out, u64 elapsed, u32 comparisons, bool found, bool indexed)
    {
        out.ticks += elapsed;
        ++out.calls;
        if (found) ++out.hits;
        if (indexed) ++out.indexed;
        else if (xr_sound_lookup_mode) ++out.fallback;
        out.comparisons += comparisons;
    }

    struct Index {
        enum { Capacity = 8192, MaxEntries = Capacity * 3 / 4, MaxProbe = 64 };
        struct Entry {
            CSoundRender_Source* source;
        };

        Entry entries[Capacity];
        const CSoundRender_Core* owner;
        unsigned count;
        bool complete;

        static u32 hash(LPCSTR name)
        {
            u32 value = 2166136261u;
            while (*name) {
                value ^= static_cast<unsigned char>(*name++);
                value *= 16777619u;
            }
            return value;
        }

        void clear(const CSoundRender_Core* instance)
        {
            ZeroMemory(entries, sizeof(entries));
            owner = instance;
            count = 0;
            complete = true;
        }

        Entry* inspect(LPCSTR name, u32 code, u32& comparisons)
        {
            for (unsigned probe=0; probe<MaxProbe; ++probe) {
                Entry& entry = entries[(code+probe)&(Capacity-1)];
                if (!entry.source)
                    return &entry;
                ++comparisons;
                if (xr_strcmp(*entry.source->fname,name)==0)
                    return &entry;
            }
            return NULL;
        }

        void add(CSoundRender_Source* source)
        {
            const LPCSTR name = *source->fname;
            const u32 code = hash(name);
            u32 ignored = 0;
            Entry* slot = inspect(name,code,ignored);
            if (!slot || (!slot->source && count==MaxEntries)) {
                complete = false;
                return;
            }
            if (slot->source)
                return;

            slot->source = source;
            ++count;
        }
    } index;
}
}

extern "C" void xr_sound_lookup_audit_totals(u32* checks, u32* mismatches)
{
    *checks = u32(InterlockedCompareExchange(&sound_lookup::auditChecks,0,0));
    *mismatches = u32(InterlockedCompareExchange(&sound_lookup::auditMismatch,0,0));
}

extern "C" void xr_sound_lookup_enable(bool enabled)
{
    InterlockedExchange(&sound_lookup::traceThread, enabled ? LONG(GetCurrentThreadId()) : 0);
}

extern "C" void xr_sound_lookup_begin_session()
{
    ZeroMemory(&sound_lookup::session, sizeof(sound_lookup::session));
    InterlockedExchange(&sound_lookup::sessionThread,LONG(GetCurrentThreadId()));
}

extern "C" void xr_sound_lookup_end_session(sound_lookup::Frame* out)
{
    InterlockedExchange(&sound_lookup::sessionThread,0);
    *out = sound_lookup::session;
}

extern "C" void xr_sound_lookup_take(sound_lookup::Frame* out)
{
    *out = sound_lookup::frame;
    ZeroMemory(&sound_lookup::frame, sizeof(sound_lookup::frame));
}

extern "C" void xr_sound_lookup_reset(const CSoundRender_Core* owner)
{
    if (sound_lookup::index.owner==owner)
        sound_lookup::index.clear(NULL);
}
