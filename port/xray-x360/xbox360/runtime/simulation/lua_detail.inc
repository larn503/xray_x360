namespace npc_lua_detail {
enum Phase { Empty, Prelude, Light, State, Trade, Sound, Tip, Info, Count };
const char* const callbackName="cordon_npc_route_phase";
particle_cost::Cost costs[Count];
bool profile, trim, overlayVerified, installed;
unsigned active=Count, errors;
u64 started;

int mark(lua_State* L)
{
    if (npc_base_cost::depth!=1 || !particle_cost::onRouteThread()) return 0;
    const u64 now=particle_cost::timer();
    const int command=lua_tointeger(L,1);
    if (command>0 && command<=Count && active==Count) {
        active=command-1;
        started=now;
    } else if (command<0 && command>=-int(Count) && active==unsigned(-command-1)) {
        const u64 elapsed=now-started;
        particle_cost::Cost& cost=costs[active];
        ++cost.calls;
        cost.ticks+=elapsed;
        if (elapsed>cost.maxTicks) cost.maxTicks=elapsed;
        active=Count;
    } else {
        ++errors;
        active=Count;
    }
    return 0;
}

void begin(lua_State* L)
{
    if (!profile && !trim) return;
    ZeroMemory(costs,sizeof(costs));
    errors=0;
    active=Count;
    overlayVerified=false;
    installed=false;
    if (!L) return;
    const int top=lua_gettop(L);
    lua_pushliteral(L,"xr_motivator");
    lua_rawget(L,LUA_GLOBALSINDEX);
    if (lua_istable(L,-1)) {
        lua_pushliteral(L,"cordon_npc_test_overlay");
        lua_rawget(L,-2);
        const char* mode=lua_tostring(L,-1);
        overlayVerified=mode && !strcmp(mode,profile ? "profile" : "trim");
    }
    lua_settop(L,top);
    if (!profile || !overlayVerified) return;
    lua_pushstring(L,callbackName);
    lua_rawget(L,LUA_GLOBALSINDEX);
    const bool available=lua_isnil(L,-1);
    lua_settop(L,top);
    if (!available) return;
    lua_pushstring(L,callbackName);
    lua_pushcfunction(L,mark);
    lua_rawset(L,LUA_GLOBALSINDEX);
    installed=true;
}

bool remove(lua_State* L)
{
    if (!installed || !L) return !profile;
    lua_pushstring(L,callbackName);
    lua_rawget(L,LUA_GLOBALSINDEX);
    const bool ownsCallback=lua_tocfunction(L,-1)==mark;
    lua_pop(L,1);
    if (!ownsCallback) return false;
    lua_pushstring(L,callbackName);
    lua_pushnil(L);
    lua_rawset(L,LUA_GLOBALSINDEX);
    installed=false;
    return true;
}
}
