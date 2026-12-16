namespace {
    u64 level_gc_budget_ticks;
    bool userdata_spans_enabled;
    void record(LPCSTR format,...);
}

extern "C" u64 xr_lua_gc_slice_clock()
{
    return particle_cost::timer();
}

extern "C" int xr_lua_gc_slice_low_memory()
{
    MEMORYSTATUS memory = {};
    memory.dwLength = sizeof(memory);
    GlobalMemoryStatus(&memory);
    return memory.dwAvailPhys < 32u*1024u*1024u;
}

extern "C" int xr_level_gc_run(lua_State* vm, int request)
{
    if (userdata_spans_enabled) xr_userdata_span_prepare(vm,256);
    if (!level_gc_budget_ticks) return lua_gc(vm,LUA_GCSTEP,request);
    return xr_lua_gc_sliced(vm,request,level_gc_budget_ticks,0);
}

static void gc_slice_fields(const char* prefix, const char* phase, const LevelGcSliceStats& begin)
{
    LevelGcSliceStats end;
    xr_lua_gc_slice_snapshot(&end);
    record("%s phase=%s calls=%u started=%u resumed=%u completed=%u yielded=%u closed=%u replaced=%u foreign=%u steps=%u pressure=%u peak_age=%u pending_begin=%u pending_end=%u\n",
        prefix,phase,end.calls-begin.calls,end.started-begin.started,end.resumed-begin.resumed,
        end.completed-begin.completed,end.yielded-begin.yielded,end.closed-begin.closed,
        end.replaced-begin.replaced,end.foreign-begin.foreign,end.inner_steps-begin.inner_steps,
        end.pressure-begin.pressure,end.peak_age,begin.pending,end.pending);
}
