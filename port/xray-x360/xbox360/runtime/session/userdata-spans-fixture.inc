namespace userdata_span_fixture {
    enum { Objects = 160, LateObject = Objects + 1, FirstDead = 153 };
    struct Trace {
        unsigned order[LateObject], count;
    };

    int finalized(lua_State* vm)
    {
        Trace* const trace = static_cast<Trace*>(lua_touserdata(vm,lua_upvalueindex(1)));
        const unsigned id = *static_cast<unsigned*>(lua_touserdata(vm,1));
        if (trace->count < LateObject) trace->order[trace->count] = id;
        ++trace->count;
        if (id == FirstDead) {
            lua_pushvalue(vm,1);
            lua_setfield(vm,LUA_REGISTRYINDEX,"span_fixture_resurrection");
        }
        return 0;
    }

    void add_userdata(lua_State* vm, unsigned id, bool keep)
    {
        *static_cast<unsigned*>(lua_newuserdata(vm,sizeof(unsigned))) = id;
        lua_pushvalue(vm,3);
        lua_setmetatable(vm,-2);
        lua_pushvalue(vm,-1);
        lua_rawseti(vm,2,id);
        if (keep) lua_rawseti(vm,1,id);
        else lua_pop(vm,1);
    }

    bool run(lua_State* vm, Trace& trace, bool prepare, bool full_gc)
    {
        lua_gc(vm,LUA_GCSTOP,0);
        lua_newtable(vm); // Strong roots.
        lua_newtable(vm); // Weak values.
        lua_newtable(vm);
        lua_pushliteral(vm,"v");
        lua_setfield(vm,-2,"__mode");
        lua_setmetatable(vm,2);
        lua_newtable(vm); // Userdata metatable.
        lua_pushlightuserdata(vm,&trace);
        lua_pushcclosure(vm,finalized,1);
        lua_setfield(vm,3,"__gc");
        for (unsigned id=1; id<=Objects; ++id) add_userdata(vm,id,id%17!=0);
        if (!xr_userdata_span_fixture_mark(vm)) return false;
        if (prepare) xr_userdata_span_prepare(vm,Objects+1);
        // Exercise a node prepended after the scanner captured its cursor.
        add_userdata(vm,LateObject,false);
        if (!full_gc && !xr_userdata_span_fixture_atomic(vm)) return false;
        lua_gc(vm,LUA_GCCOLLECT,0);
        if (trace.count != 10 || trace.order[0]!=LateObject || trace.order[1]!=FirstDead) return false;
        for (unsigned id=1; id<=LateObject; ++id) {
            lua_rawgeti(vm,2,id);
            const bool keep = id<=Objects && id%17!=0;
            const bool good = keep ? lua_touserdata(vm,-1) != NULL : lua_isnil(vm,-1)!=0;
            lua_pop(vm,1);
            if (!good) return false;
        }
        lua_getfield(vm,LUA_REGISTRYINDEX,"span_fixture_resurrection");
        const unsigned* const revived = static_cast<const unsigned*>(lua_touserdata(vm,-1));
        const bool good = revived && *revived==FirstDead;
        lua_pop(vm,1);
        return good;
    }

    bool compare(bool full_gc)
    {
        Trace stock = {}, experiment = {};
        lua_State* const control = luaL_newstate();
        lua_State* const candidate = luaL_newstate();
        const bool same = control && candidate && run(control,stock,false,full_gc) &&
            run(candidate,experiment,true,full_gc) && stock.count==experiment.count &&
            !memcmp(stock.order,experiment.order,sizeof(stock.order));
        if (control) lua_close(control);
        if (candidate) lua_close(candidate);
        return same && stock.count==LateObject && experiment.count==LateObject &&
            !memcmp(stock.order,experiment.order,sizeof(stock.order));
    }
}
