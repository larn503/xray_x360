#pragma once

extern "C" {
#include "../xrLua/src/lua.h"
#include "../xrLua/src/lauxlib.h"
}

namespace xr_script_browser {
inline const char* reason()
{
    return "SCRIPT_CAPABILITY_UNAVAILABLE operation=server_browser platform=Xbox";
}
// Leaf C callback: no typed argument conversion or C++ object to unwind.
inline int reject(lua_State* state)
{
    return luaL_error(state,"%s",reason());
}
inline void install_global(lua_State* state)
{
    lua_pushcfunction(state,reject);
    lua_setglobal(state,"CServerList");
}
inline bool install_method(lua_State* state,const char* class_name,const char* method_name)
{
    const int top=lua_gettop(state);
    lua_getglobal(state,class_name);
    bool valid=lua_type(state,-1)==LUA_TUSERDATA && lua_getmetatable(state,-1)!=0;
    if(valid) {
        lua_pushliteral(state,"__luabind_classrep");
        lua_rawget(state,-2);
        valid=lua_toboolean(state,-1)!=0;
        lua_pop(state,2);
    }
    if(valid) {
        lua_pushstring(state,method_name);
        lua_pushcfunction(state,reject);
        // Genuine luabind __newindex installs both instance/default tables.
        lua_settable(state,-3);
    }
    lua_settop(state,top);
    return valid;
}
}
