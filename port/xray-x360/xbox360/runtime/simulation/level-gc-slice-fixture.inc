static bool verify_gc_slice(unsigned& compared, unsigned& retained, unsigned& yielded)
{
    LevelGcSliceStats before, after;
    xr_lua_gc_slice_snapshot(&before);
    bool same = !before.pending;
    lua_State* const original = luaL_newstate();
    lua_State* const sliced = luaL_newstate();
    same = same && make_sweep_test(original,91,200) && make_sweep_test(sliced,91,200);
    for (unsigned request=0; same && request<12; ++request) {
        if ((request&3)==0) {
            for (unsigned n=0; n<384; ++n) {
                char name[48];
                sprintf_s(name,"slice-fixture-%u-%u",request,n);
                lua_pushstring(original,name);
                lua_pop(original,1);
                lua_pushstring(sliced,name);
                lua_pop(sliced,1);
            }
        }
        const int expected = lua_gc(original,LUA_GCSTEP,10);
        int actual = 0;
        for (unsigned slice=0; slice<120000; ++slice) {
            actual = xr_lua_gc_sliced(sliced,10,0,1);
            xr_lua_gc_slice_snapshot(&after);
            if (!after.pending) break;
        }
        unsigned check[2][9];
        xr_cordon_gc_snapshot(original,check[0]);
        xr_cordon_gc_snapshot(sliced,check[1]);
        same = !after.pending && expected==actual && !memcmp(check[0],check[1],sizeof(check[0]));
        if (same) ++compared;
    }
    for (unsigned i=1; same && i<=512; ++i) {
        lua_rawgeti(original,-1,i);
        lua_rawgeti(sliced,-1,i);
        const char* a = lua_tostring(original,-1);
        const char* b = lua_tostring(sliced,-1);
        same = a && b && !strcmp(a,b);
        if (same) ++retained;
        lua_pop(original,1);
        lua_pop(sliced,1);
    }
    if (original) lua_close(original);
    if (sliced) lua_close(sliced);
    xr_lua_gc_slice_snapshot(&after);
    yielded = after.yielded-before.yielded;
    if (!same || compared!=12 || retained!=512 || !yielded || after.pending ||
        after.completed-before.completed!=compared) return false;

    // Exercise the close hook while a real request still owns a VM.
    lua_State* const closing = luaL_newstate();
    if (!closing) return false;
    const bool initialized = make_sweep_test(closing,92,200);
    if (initialized) xr_lua_gc_sliced(closing,10,0,1);
    xr_lua_gc_slice_snapshot(&before);
    lua_close(closing);
    xr_lua_gc_slice_snapshot(&after);
    return initialized && before.pending && !after.pending && after.closed==before.closed+1;
}
