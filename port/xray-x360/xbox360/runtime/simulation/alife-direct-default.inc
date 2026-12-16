#include <luabind/detail/class_registry.hpp>
#include <luabind/detail/class_rep.hpp>

namespace {
    char native_default_key;
    bool direct_default;
    u32 direct_returns, dispatched;

    // Keep the original closure in the Lua VM's registry, so it follows the
    // lifetime of that VM and does not cache a decision for any script object.
    void pin_zone_enabled_default(lua_State* state)
    {
        luabind::detail::class_rep* rep = luabind::detail::class_registry::get_registry(state)->
            find_class(LUABIND_TYPEID(CSE_ALifeSmartZone));
        if (!rep) {
            direct_default = false;
            return;
        }
        lua_pushlightuserdata(state,&native_default_key);
        rep->get_default_table(state);
        lua_pushliteral(state,"enabled");
        lua_rawget(state,-2);
        lua_remove(state,-2);
        direct_default = lua_iscfunction(state,-1) != 0;
        lua_rawset(state,LUA_REGISTRYINDEX);
    }

    class ZoneAdmissionWrapper : public CWrapperAbstractZone<CSE_ALifeSmartZone> {
        typedef CWrapperAbstractZone<CSE_ALifeSmartZone> Wrapper;

    public:
        explicit ZoneAdmissionWrapper(LPCSTR section) : Wrapper(section) {}

        virtual bool enabled(CSE_ALifeMonsterAbstract* object) const
        {
            if (!direct_default)
                return Wrapper::enabled(object);

            const luabind::wrapped_self_t& self = luabind::detail::wrap_access::ref(*this);
            lua_State* state = self.state();
            self.get(state);
            luabind::detail::do_call_member_selection(state,"enabled");
            if (lua_iscfunction(state,-1)) {
                lua_pushlightuserdata(state,&native_default_key);
                lua_rawget(state,LUA_REGISTRYINDEX);
                const bool is_default = lua_rawequal(state,-1,-2) != 0;
                lua_pop(state,1);
                if (is_default) {
                    lua_pop(state,1);
                    ++direct_returns;
                    return CSE_ALifeSmartZone::enabled(object);
                }
            }

            // Reuse the selected function and the ordinary luabind return
            // policy. Script callbacks and Lua errors keep the original path.
            ++dispatched;
            self.get(state);
            typedef boost::tuples::tuple<CSE_ALifeMonsterAbstract* const*> Arguments;
            return luabind::detail::proxy_member_caller<bool,Arguments>(state,Arguments(&object));
        }
    };
}

extern "C" void xr_zone_admission_dispatch(u32 (&out)[2])
{
    out[0] = direct_returns;
    out[1] = dispatched;
}
