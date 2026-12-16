extern "C" void xr_cordon_gc_snapshot(lua_State*,unsigned*);
extern "C" void xr_cordon_gc_fixture_step(lua_State*);

static bool make_sweep_test(lua_State* vm,unsigned cycle,unsigned multiplier)
{
    if (!vm) return false;
    lua_gc(vm,LUA_GCSTOP,0);
    lua_createtable(vm,512,0);
    for (unsigned i=0;i<4096;++i) {
        char bytes[40];
        sprintf_s(bytes,"cordon-sweep-%u-%u",cycle,i);
        lua_pushstring(vm,bytes);
        if ((i&7)==0)
            lua_rawseti(vm,-2,i/8+1);
        else
            lua_pop(vm,1);
    }
    lua_gc(vm,LUA_GCSETSTEPMUL,multiplier);
    lua_gc(vm,LUA_GCRESTART,0);
    return lua_gettop(vm)==1;
}

static bool verify_sweep_batches(unsigned& steps,unsigned& sweepSteps,unsigned& cycleCount,unsigned& mutatorChecks)
{
    const bool prior=xr_cordon_batch_sweep!=0;
    const unsigned multipliers[]={25,100,200,800};
    bool pass=true;
    for (unsigned n=0;n<_countof(multipliers) && pass;++n) {
        lua_State* vm[2]={luaL_newstate(),luaL_newstate()};
        pass=make_sweep_test(vm[0],n,multipliers[n]) && make_sweep_test(vm[1],n,multipliers[n]);
        bool completed=false;
        for (unsigned i=0;i<10000 && pass;++i) {
            unsigned before[9];
            unsigned result[2][9];
            xr_cordon_gc_snapshot(vm[0],before);
            for (unsigned mode=0;mode<2;++mode) {
                xr_cordon_batch_sweep=mode;
                xr_cordon_gc_fixture_step(vm[mode]);
                xr_cordon_gc_snapshot(vm[mode],result[mode]);
            }
            ++steps;
            if (before[0]==2 || result[0][0]==2 || result[0][7]>before[7]) ++sweepSteps;
            pass=memcmp(result[0],result[1],sizeof(result[0]))==0;
            if (result[0][0]==0) { completed=true; break; }
        }
        if (pass && completed) {
            ++cycleCount;
            for (unsigned index=1;index<=512 && pass;++index) {
                lua_rawgeti(vm[0],-1,index);
                lua_rawgeti(vm[1],-1,index);
                const char* a=lua_tostring(vm[0],-1);
                const char* b=lua_tostring(vm[1],-1);
                pass=a && b && strcmp(a,b)==0;
                ++mutatorChecks;
                lua_pop(vm[0],1);
                lua_pop(vm[1],1);
            }
        }
        else pass=false;
        for (unsigned mode=0;mode<2;++mode)
            if (vm[mode]) lua_close(vm[mode]);
    }
    xr_cordon_batch_sweep=prior ? 1u : 0u;
    return pass && sweepSteps && mutatorChecks==2048;
}
