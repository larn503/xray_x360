#ifndef XR_RENDERER_LUA_VM_XBOX_H
#define XR_RENDERER_LUA_VM_XBOX_H
#ifndef _XBOX
#error Native renderer VM ownership helpers are Xbox-only
#endif
struct lua_State;
// Shared by the genuine resource owner and its component fixture. Preserve
// immediate owner assignment and the original allocation/error/close behavior.
extern "C" void xr_r1_renderer_lua_initialize_xbox(lua_State*& owner);
extern "C" void xr_r1_renderer_lua_destroy_xbox(lua_State*& owner);
#endif
