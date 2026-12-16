// Executed against the actual inherited VM on both native and Windows paths.
#include <stdlib.h>
extern "C" {
#include "../../xrLua/src/lua.h"
#include "../../xrLua/src/lauxlib.h"
#include "../../xrLua/src/lualib.h"
#include "../../xrLua/src/luajit.h"
#include "../../xrLua/src/lcoco.h"
}
struct lua_allocations {size_t live,peak;u32 calls,frees;bool fail,valid;};
struct lua_result {u32 cases,passed,cycles,resumed;size_t peak;int jit_mode,integers[24];char first_failure[64];};
static void* vm_allocate(void* user,void* pointer,size_t old_size,size_t new_size)
{
    lua_allocations& a=*(lua_allocations*)user;++a.calls;
    if(!new_size){if(pointer){if(old_size>a.live)a.valid=false;else a.live-=old_size;free(pointer);++a.frees;}return NULL;}
    if(a.fail)return NULL;
    void* result=realloc(pointer,new_size);if(!result)return NULL;
    if(pointer){if(old_size>a.live)a.valid=false;else a.live-=old_size;}
    a.live+=new_size;if(a.live>a.peak)a.peak=a.live;return result;
}
static void vm_case(lua_result& r,bool valid,LPCSTR name)
{
    ++r.cases;if(valid)++r.passed;else if(!r.first_failure[0])strcpy_s(r.first_failure,sizeof(r.first_failure),name);
}
static int vm_add(lua_State* L){lua_pushnumber(L,luaL_checknumber(L,1)+luaL_checknumber(L,2));return 1;}
static u32 vm_resumed=0;
static int vm_yield(lua_State* L)
{
    volatile double preserved=1.25;volatile int guard=0x13579bdf;
    lua_pushinteger(L,31);const int arguments=lua_yield(L,1);
    if(arguments||guard!=0x13579bdf||preserved!=1.25)return luaL_error(L,"Coco C frame changed");
    ++vm_resumed;lua_pushinteger(L,47);return 1;
}
static bool vm_number(lua_State* L,LPCSTR source,double expected)
{
    lua_settop(L,0);if(luaL_loadbuffer(L,source,strlen(source),"=session_fixture")||lua_pcall(L,0,1,0))return false;
    return lua_isnumber(L,-1)&&lua_tonumber(L,-1)==expected;
}
static lua_result vm_fixture()
{
    lua_result r;ZeroMemory(&r,sizeof(r));vm_resumed=0;
    for(u32 cycle=0;cycle<2;++cycle){
        lua_allocations a;ZeroMemory(&a,sizeof(a));a.valid=true;
        lua_State* L=lua_newstate(vm_allocate,&a);vm_case(r,L!=NULL,"create");if(!L)break;
        luaopen_base(L);luaopen_table(L);luaopen_string(L);luaopen_math(L);luaopen_debug(L);luaopen_coco(L);lua_settop(L,0);
        lua_pushcfunction(L,vm_add);lua_setglobal(L,"native_add");lua_pushcfunction(L,vm_yield);lua_setglobal(L,"native_yield");
        r.jit_mode=luaJIT_setmode(L,0,LUAJIT_MODE_ENGINE|LUAJIT_MODE_OFF);
        const bool capability=
#ifdef _XBOX
            r.jit_mode==-1;
#else
            r.jit_mode==1;
#endif
        LPCSTR sample="return 7";const int load=luaL_loadbuffer(L,sample,strlen(sample),"=jit_capability");
        const int compile=load?-99:luaJIT_compile(L,0);const int call=load?-99:lua_pcall(L,0,1,0);
        vm_case(r,capability&&!load&&compile==3&&!call&&lua_tonumber(L,-1)==7,"real_interpreter_fallback");
        vm_case(r,vm_number(L,"local s=0 for i=1,100 do s=s+i end return s+1.25*4",5055),"arithmetic");
        vm_case(r,vm_number(L,"local n=2 local function f(x) n=n+x return n end local t=setmetatable({}, {__index=function(_,k) if k=='y' then return 11 end end}) return f(3)+f(4)+t.y",25),"closures_metatable");
        vm_case(r,vm_number(L,"local s='a\\000b' if string.byte(s,2)~=0 then error('binary string') end return string.len(s)",3),"binary_strings");
        vm_case(r,vm_number(L,"return native_add(12,30)",42),"C_callback");
        lua_settop(L,0);sample="local =";const int syntax=luaL_loadbuffer(L,sample,strlen(sample),"=bad_syntax");vm_case(r,syntax==LUA_ERRSYNTAX&&lua_isstring(L,-1),"syntax_error");
        lua_settop(L,0);sample="error('session_expected_error')";const int loaded=luaL_loadbuffer(L,sample,strlen(sample),"=runtime_error");
        const int error=loaded?loaded:lua_pcall(L,0,0,0);vm_case(r,error==LUA_ERRRUN&&lua_tostring(L,-1)&&strstr(lua_tostring(L,-1),"session_expected_error"),"protected_runtime_error");
        lua_settop(L,0);lua_pushstring(L,"retained");const int ref=luaL_ref(L,LUA_REGISTRYINDEX);lua_rawgeti(L,LUA_REGISTRYINDEX,ref);
        vm_case(r,ref>0&&lua_isstring(L,-1)&&!strcmp(lua_tostring(L,-1),"retained"),"registry_reference");luaL_unref(L,LUA_REGISTRYINDEX,ref);
        lua_settop(L,0);lua_State* T=lua_newthread(L);sample="coroutine.yield(17) return 23";
        const int thread_load=luaL_loadbuffer(T,sample,strlen(sample),"=lua_coroutine");const int yielded=thread_load?thread_load:lua_resume(T,0);
        bool thread_ok=yielded==LUA_YIELD&&lua_tonumber(T,-1)==17;lua_settop(T,0);
        thread_ok=thread_ok&&lua_resume(T,0)==0&&lua_tonumber(T,-1)==23;vm_case(r,thread_ok,"Lua_coroutine");
        lua_settop(L,0);T=lua_newcthread(L,65536);sample="return native_yield()+1";
        const int coco_load=luaL_loadbuffer(T,sample,strlen(sample),"=Coco_coroutine");const int coco_yield=coco_load?coco_load:lua_resume(T,0);
        bool coco_ok=coco_yield==LUA_YIELD&&lua_tonumber(T,-1)==31;lua_settop(T,0);
        coco_ok=coco_ok&&lua_resume(T,0)==0&&lua_tonumber(T,-1)==48&&vm_resumed==cycle+1;vm_case(r,coco_ok,"Coco_C_frame");
        lua_settop(L,0);sample="return debug.traceback('fixture_trace')";const int trace_load=luaL_loadbuffer(L,sample,strlen(sample),"=trace");
        const int trace=trace_load?trace_load:lua_pcall(L,0,1,0);vm_case(r,!trace&&lua_tostring(L,-1)&&strstr(lua_tostring(L,-1),"fixture_trace")&&strstr(lua_tostring(L,-1),"stack traceback"),"debug_traceback");
        double fractions[]={.5,1.5,2.5,-.5,-1.5,3.9,-3.9,1.49,1.51,-1.49,-1.51,0.,-0.,2147483646.5,2147483647.,2147483647.49,2147483647.5,2147483648.,-2147483648.,-2147483648.5,-2147483649.,0.,0.,0.};
        const u64 special[]={0x7ff0000000000000ui64,0xfff0000000000000ui64,0x7ff8000000000000ui64};
        for(u32 n=0;n<3;++n)CopyMemory(&fractions[21+n],&special[n],8);
        for(u32 n=0;n<24;++n){lua_settop(L,0);lua_pushnumber(L,fractions[n]);r.integers[n]=int(lua_tointeger(L,-1));}
        lua_settop(L,0);const u32 frees=a.frees;lua_gc(L,LUA_GCCOLLECT,0);vm_case(r,a.valid&&a.frees>frees,"collect");
        lua_close(L);vm_case(r,a.valid&&a.live==0,"close_all_Lua_allocations");if(a.peak>r.peak)r.peak=a.peak;++r.cycles;
    }
    lua_allocations fail;ZeroMemory(&fail,sizeof(fail));fail.fail=true;fail.valid=true;
    lua_State* failed=lua_newstate(vm_allocate,&fail);vm_case(r,!failed&&!fail.live&&fail.valid,"initial_allocation_failure");if(failed)lua_close(failed);
    r.resumed=vm_resumed;return r;
}
