    static int admission_clock(lua_State* state)
    {
        LARGE_INTEGER tick;
        QueryPerformanceCounter(&tick);
        lua_pushnumber(state,lua_Number(tick.QuadPart));
        return 1;
    }

    static bool admission_probe_window(const char* phase, bool begin)
    {
        lua_State* state = ai().script_engine().lua();
        if (!state)
            return false;
        static const char* const labels[] = {
            "enabled","disabled","unavailable","locked","delegated","acceptance",
            "npc_rule","capacity","level","community","preset","type","job","accepted"
        };
        enum { label_count = sizeof(labels)/sizeof(labels[0]) };
        u64 values[label_count][3] = {};
        const int top = lua_gettop(state);
        lua_pushliteral(state,"smart_terrain");
        lua_rawget(state,LUA_GLOBALSINDEX);
        bool ok = lua_istable(state,-1) != 0;
        if (ok) {
            lua_pushliteral(state,"cordon_admission_window");
            lua_rawget(state,-2);
            ok = lua_isfunction(state,-1) != 0;
        }
        if (ok) {
            if (begin) lua_pushcfunction(state,admission_clock);
            else lua_pushnil(state);
            ok = lua_pcall(state,1,begin ? 0 : 1,0) == 0;
        }
        if (ok && !begin) {
            ok = lua_istable(state,-1) != 0;
            for (unsigned i=0; ok && i<label_count; ++i)
                for (unsigned field=0; ok && field<3; ++field) {
                    lua_rawgeti(state,-1,int(i*3+field+1));
                    if (!lua_isnil(state,-1)) {
                        const lua_Number number = lua_tonumber(state,-1);
                        ok = lua_type(state,-1)==LUA_TNUMBER && number>=0 && number<9007199254740992.0;
                        if (ok) {
                            values[i][field]=u64(number);
                            ok = number == lua_Number(values[i][field]);
                        }
                    }
                    lua_pop(state,1);
                }
        }
        lua_settop(state,top);
        if (!ok)
            record("XCEL_VILLAGE_ADMISSION_ERROR phase=%s begin=%u\n",phase,unsigned(begin));
        else if (!begin)
            for (unsigned i=0; i<label_count; ++i)
                record("XCEL_VILLAGE_ADMISSION phase=%s reason=%s calls=%I64u samples=%I64u ticks=%I64u\n",
                    phase,labels[i],values[i][0],values[i][1],values[i][2]);
        return ok;
    }
