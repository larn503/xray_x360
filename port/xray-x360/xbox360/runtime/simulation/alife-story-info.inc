#include <luabind/detail/class_registry.hpp>
#include <luabind/detail/class_rep.hpp>

namespace {
    bool story_info_enabled, story_info_verify, story_info_pinned_keys;
    volatile LONG story_info_found, story_info_missing, story_info_declined;

    enum StoryBinding {
        StockAlife=1, SimulatorClass, StockMethod, StockIndex, StockGc, BindingCount=StockGc,
        AlifeKey, MethodKey, IndexKey, GcKey, PinnedBindingCount=GcKey
    };

    void raw_member(lua_State* state, const char* key)
    {
        lua_pushstring(state,key);
        lua_rawget(state,-2);
    }

    template <bool Pinned>
    void push_binding_key(lua_State* state, StoryBinding slot, const char* name)
    {
        if (Pinned)
            lua_pushvalue(state,lua_upvalueindex(slot));
        else
            lua_pushstring(state,name);
    }

    template <bool Pinned>
    bool stock_story_binding(lua_State* state)
    {
        if (lua_type(state,1)!=LUA_TSTRING || lua_gethook(state))
            return false;
        if (Pinned)
            lua_pushvalue(state,lua_upvalueindex(AlifeKey));
        else
            lua_pushliteral(state,"alife");
        lua_rawget(state,LUA_GLOBALSINDEX);
        const bool stock_alife = lua_rawequal(state,-1,lua_upvalueindex(StockAlife)) != 0;
        lua_pop(state,1);
        if (!stock_alife)
            return false;

        luabind::detail::class_rep* rep = static_cast<luabind::detail::class_rep*>(
            lua_touserdata(state,lua_upvalueindex(SimulatorClass)));
        rep->get_table(state);
        if (!lua_istable(state,-1)) {
            lua_pop(state,1);
            return false;
        }
        push_binding_key<Pinned>(state,MethodKey,"has_info");
        lua_rawget(state,-2);
        const bool stock_method = lua_rawequal(state,-1,lua_upvalueindex(StockMethod)) != 0;
        lua_pop(state,2);
        if (!stock_method)
            return false;

        luabind::detail::getref(state,rep->metatable_ref());
        if (!lua_istable(state,-1)) {
            lua_pop(state,1);
            return false;
        }
        push_binding_key<Pinned>(state,IndexKey,"__index");
        lua_rawget(state,-2);
        const bool stock_index = lua_rawequal(state,-1,lua_upvalueindex(StockIndex)) != 0;
        lua_pop(state,1);
        push_binding_key<Pinned>(state,GcKey,"__gc");
        lua_rawget(state,-2);
        const bool stock_gc = lua_rawequal(state,-1,lua_upvalueindex(StockGc)) != 0;
        lua_pop(state,2);
        return stock_index && stock_gc;
    }

    bool stock_story_result(lua_State* state)
    {
        lua_pushvalue(state,lua_upvalueindex(StockAlife));
        lua_call(state,0,1);
        if (lua_isnil(state,-1)) {
            lua_pop(state,1);
            return false;
        }
        lua_pushvalue(state,lua_upvalueindex(StockMethod));
        lua_pushvalue(state,-2);
        lua_pushnumber(state,0);
        lua_pushvalue(state,1);
        lua_call(state,3,1);
        const bool result = lua_toboolean(state,-1) != 0;
        lua_pop(state,2);
        return result;
    }

    template <bool Pinned>
    int story_info(lua_State* state)
    {
        if (!stock_story_binding<Pinned>(state)) {
            if (story_info_verify)
                InterlockedIncrement(&story_info_declined);
            lua_pushnil(state);
            return 1;
        }
        CALifeSimulator* world = alife();
        const bool found = world && has_info(world,0,lua_tostring(state,1));
        if (story_info_verify) {
            R_ASSERT(found==stock_story_result(state));
            if (found) InterlockedIncrement(&story_info_found);
            else InterlockedIncrement(&story_info_missing);
        }
        lua_pushboolean(state,found);
        return 1;
    }

    void register_story_info(lua_State* state)
    {
        if (!story_info_enabled)
            return;
        using namespace luabind::detail;
        class_rep* rep = class_registry::get_registry(state)->find_class(LUABIND_TYPEID(CALifeSimulator));
        if (!rep)
            return;

        const int top = lua_gettop(state);
        lua_pushliteral(state,"alife");
        lua_rawget(state,LUA_GLOBALSINDEX);
        lua_pushliteral(state,"alife_simulator");
        lua_rawget(state,LUA_GLOBALSINDEX);
        if (lua_iscfunction(state,top+StockAlife) && lua_touserdata(state,top+SimulatorClass)==rep) {
            rep->get_table(state);
            if (!lua_istable(state,-1)) {
                lua_settop(state,top);
                return;
            }
            raw_member(state,"has_info");
            lua_remove(state,-2);
            getref(state,rep->metatable_ref());
            if (!lua_istable(state,-1)) {
                lua_settop(state,top);
                return;
            }
            raw_member(state,"__index");
            lua_insert(state,-2);
            raw_member(state,"__gc");
            lua_remove(state,-2);
            if (lua_iscfunction(state,top+StockMethod) && lua_iscfunction(state,top+StockIndex)) {
                if (story_info_pinned_keys) {
                    lua_pushliteral(state,"alife");
                    lua_pushliteral(state,"has_info");
                    lua_pushliteral(state,"__index");
                    lua_pushliteral(state,"__gc");
                    lua_pushcclosure(state,story_info<true>,PinnedBindingCount);
                } else {
                    lua_pushcclosure(state,story_info<false>,BindingCount);
                }
                lua_setglobal(state,"xr_cordon_story_info");
            }
        }
        lua_settop(state,top);
    }
}

extern "C" void xr_cordon_story_info_options(bool enabled, bool verify)
{
    story_info_enabled = enabled;
    story_info_verify = enabled && verify;
}

extern "C" void xr_cordon_story_info_pin_keys(bool enabled)
{
    story_info_pinned_keys = enabled;
}

extern "C" void xr_cordon_story_info_stats(u32 (&out)[3])
{
    out[0]=u32(InterlockedCompareExchange(&story_info_found,0,0));
    out[1]=u32(InterlockedCompareExchange(&story_info_missing,0,0));
    out[2]=u32(InterlockedCompareExchange(&story_info_declined,0,0));
}
