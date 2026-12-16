    using namespace sound_lookup;
    const DWORD thread = GetCurrentThreadId();
    const bool trace = DWORD(InterlockedCompareExchange(&traceThread,0,0))==thread;
    const bool sessionTrace = DWORD(InterlockedCompareExchange(&sessionThread,0,0))==thread;
    const u64 start = trace || sessionTrace ? read_counter() : 0;
    u32 comparisons = 0;
    CSoundRender_Source* found = NULL;
    bool indexed = false;
    if (xr_sound_lookup_mode) {
        if (sound_lookup::index.owner!=this) {
            sound_lookup::index.clear(this);
            for (u32 i=0; i<s_sources.size() && sound_lookup::index.complete; ++i)
                sound_lookup::index.add(s_sources[i]);
        }
        Index::Entry* slot = sound_lookup::index.inspect(id,Index::hash(id),comparisons);
        if (slot && (slot->source || sound_lookup::index.complete)) {
            indexed = true;
            found = slot->source;
        }
    }
    if (!indexed || xr_sound_lookup_mode==2) {
        CSoundRender_Source* reference = NULL;
        for (u32 i=0; i<s_sources.size(); ++i) {
            ++comparisons;
            if (xr_strcmp(*s_sources[i]->fname,id)==0) {
                reference = s_sources[i];
                break;
            }
        }
        if (indexed) {
            InterlockedIncrement(&auditChecks);
            if (found!=reference) {
                InterlockedIncrement(&auditMismatch);
                if (trace) ++frame.mismatches;
            }
        }
        found = reference;
    }
    if (trace || sessionTrace) {
        const u64 elapsed = read_counter()-start;
        if (trace) record(frame,elapsed,comparisons,found!=NULL,indexed);
        if (sessionTrace) record(session,elapsed,comparisons,found!=NULL,indexed);
    }
    if (found) return found;
