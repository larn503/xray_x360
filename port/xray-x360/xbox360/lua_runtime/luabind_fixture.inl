// NON-GAME fixture: genuine binding mechanics, never an Actor/Level substitute.
#include "../../xrLua/luabind_static_xbox.h"
#include <boost/throw_exception.hpp>
#include <luabind/luabind.hpp>
#include <luabind/object.hpp>
#include <luabind/functor.hpp>
#include <luabind/wrapper_base.hpp>
static u32 binding_live=0,binding_created=0,binding_destroyed=0;
struct binding_base {
    int field;
    binding_base(int n):field(n){++binding_live;++binding_created;}
    virtual ~binding_base(){--binding_live;++binding_destroyed;}
    virtual int value() const{return field;}
    int sum(int n) const{return field+n;}
};
struct binding_wrap:binding_base,luabind::wrap_base {
    binding_wrap(int n):binding_base(n){}
    virtual int value() const{return luabind::call_member<int>(this,"value");}
    static int default_value(const binding_base* p){return p->binding_base::value();}
};
struct binding_prefix {int tag;binding_prefix():tag(0x1234){}virtual ~binding_prefix(){}};
struct binding_derived:binding_prefix,binding_base {
    binding_derived(int n):binding_base(n){}
    virtual int value() const{return field+200;}
};
static int binding_add(int a,int b){return a+b;}
static int binding_virtual(const binding_base& b){return b.value();}
static bool binding_adjustment(const binding_derived& b){return (const char*)(const binding_base*)&b!=(const char*)&b;}
static int binding_register(lua_State* L)
{
    using namespace luabind;
    open(L);
    module(L)[
        def("fixture_add",binding_add),def("fixture_virtual",binding_virtual),def("fixture_adjustment",binding_adjustment),
        class_<binding_base,binding_wrap>("fixture_base")
            .def(constructor<int>()).def_readwrite("field",&binding_base::field)
            .def("sum",&binding_base::sum).def("value",&binding_base::value,&binding_wrap::default_value),
        class_<binding_derived,bases<binding_base> >("fixture_derived").def(constructor<int>())
    ];
    return 0;
}
struct binding_result {u32 cases,passed,cycles,created,destroyed;char first_failure[64];};
static void binding_case(binding_result& r,bool valid,LPCSTR name)
{
    ++r.cases;if(valid)++r.passed;else if(!r.first_failure[0])strcpy_s(r.first_failure,sizeof(r.first_failure),name);
}
static binding_result binding_fixture()
{
    binding_result r;ZeroMemory(&r,sizeof(r));binding_live=binding_created=binding_destroyed=0;
    for(u32 cycle=0;cycle<2;++cycle){
        lua_allocations a;ZeroMemory(&a,sizeof(a));a.valid=true;lua_State* L=lua_newstate(vm_allocate,&a);
        binding_case(r,L!=NULL,"state");if(!L)break;
        luaopen_base(L);luaopen_table(L);luaopen_string(L);luaopen_math(L);lua_settop(L,0);
        const int registration=lua_cpcall(L,binding_register,NULL);lua_getglobal(L,"class");
        binding_case(r,!registration&&lua_isfunction(L,-1),"real_registration");
        if(registration){lua_close(L);break;}
        binding_case(r,vm_number(L,"return fixture_add(12,30)",42),"bound_function");
        binding_case(r,vm_number(L,"local b=fixture_base(7) b.field=8 return b:sum(2)",10),"construct_property_method");
        binding_case(r,vm_number(L,"local d=fixture_derived(5) assert(fixture_adjustment(d)) return fixture_virtual(d)",205),"multiple_base_cast_virtual");
        lua_settop(L,0);LPCSTR setup="held=fixture_base(11) function fixture_lua_add(x) return x+held.field end";
        const bool ready=!luaL_loadbuffer(L,setup,strlen(setup),"=binding_reference")&&!lua_pcall(L,0,0,0);
        if(ready){
            binding_case(r,luabind::call_function<int>(L,"fixture_lua_add",7)==18,"call_function");
            {luabind::functor<int> function(L,"fixture_lua_add");binding_case(r,function(8)==19,"functor");}
            {luabind::object object=luabind::get_globals(L)["held"];binding_base* p=luabind::object_cast<binding_base*>(object);binding_case(r,p&&p->field==11,"typed_reference");}
        }else{binding_case(r,false,"call_function");binding_case(r,false,"functor");binding_case(r,false,"typed_reference");}
        binding_case(r,vm_number(L,"class 'fixture_lua' (fixture_base) function fixture_lua:__init(n) super(n) end function fixture_lua:value() return self.field+100 end local v=fixture_lua(9) return fixture_virtual(v)",109),"Lua_virtual_override");
        lua_settop(L,0);LPCSTR bad="local b=fixture_base(1) b:missing()";const int loaded=luaL_loadbuffer(L,bad,strlen(bad),"=binding_bad_method");
        const int error=loaded?loaded:lua_pcall(L,0,0,0);
        binding_case(r,error==LUA_ERRRUN&&lua_tostring(L,-1)&&strstr(lua_tostring(L,-1),"missing"),"protected_missing_method");
        lua_settop(L,0);lua_pushnil(L);lua_setglobal(L,"held");lua_gc(L,LUA_GCCOLLECT,0);lua_gc(L,LUA_GCCOLLECT,0);
        // Inherited C++ super_callback leaves its closure in the global table.
        lua_getglobal(L,"super");bool root=lua_isfunction(L,-1)&&lua_getupvalue(L,-1,2)!=NULL;
        if(root){root=lua_isuserdata(L,-1)!=0;lua_getfield(L,-1,"field");root=root&&lua_tonumber(L,-1)==9;}
        binding_case(r,root&&binding_live==1&&binding_created==(cycle+1)*5&&binding_destroyed+1==binding_created,"inherited_super_root");
        lua_settop(L,0);lua_pushnil(L);lua_setglobal(L,"super");lua_gc(L,LUA_GCCOLLECT,0);lua_gc(L,LUA_GCCOLLECT,0);
        binding_case(r,!binding_live&&binding_created==(cycle+1)*5&&binding_created==binding_destroyed,"ownership_collection");
        lua_close(L);binding_case(r,a.valid&&!a.live&&!binding_live&&binding_created==binding_destroyed,"state_cleanup");++r.cycles;
    }
    r.created=binding_created;r.destroyed=binding_destroyed;return r;
}
