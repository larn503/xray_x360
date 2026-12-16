static const char lookupSemantics[] =
    "local t={n=7, flag=false, [2]=13}\n"
    "function t:method(v) return self.n+v end\n"
    "assert(t:method(3)==10 and t.flag==false and t[2]==13 and t.none==nil)\n"
    "local hits=0\n"
    "local meta={__index=function(self,key) hits=hits+1; return key=='n' and 99 or nil end}\n"
    "local p=setmetatable({flag=false},meta)\n"
    "assert(p.flag==false and p.none==nil and p.n==99 and hits==2)\n"
    "p.n=4; assert(p.n==4 and hits==2); p.n=nil; assert(p.n==99 and hits==3)\n"
    "meta.__index=t; assert(p:method(2)==9 and p[2]==13 and hits==3)\n"
    "meta.__index=function() error('lookup-marker') end\n"
    "local ok,message=pcall(function() return p.n end)\n"
    "assert(not ok and tostring(message):find('lookup-marker',1,true))\n"
    "local loop={}; setmetatable(loop,{__index=loop})\n"
    "ok,message=pcall(function() return loop.n end)\n"
    "assert(not ok and tostring(message):find('loop in gettable',1,true))\n"
    "lookup_value=21; lookup_false=false\n"
    "local env=getfenv(1)\n"
    "setmetatable(env,{__index=function(_,key) hits=hits+1; return key=='lookup_miss' and 39 or nil end})\n"
    "assert(lookup_value==21 and lookup_false==false and lookup_miss==39 and hits==4)\n"
    "lookup_value=nil; assert(lookup_value==nil and hits==5)\n"
    "setmetatable(env,nil)\n"
    "return hits\n";

static const char lookupBenchmark[] =
    "local t={n=7, flag=false, [2]=13}\n"
    "function t:method(v) return self.n+v end\n"
    "lookup_value=21\n"
    "return function()\n"
    "  local sum=0\n"
    "  for i=1,200000 do\n"
    "    if not t.flag then sum=sum+t:method(3)+lookup_value+t[2] end\n"
    "  end\n"
    "  return sum\n"
    "end\n";

static unsigned lookupLines, lookupLineHash;

static void lookupHook(lua_State*, lua_Debug* debug)
{
    ++lookupLines;
    lookupLineHash = (lookupLineHash ^ unsigned(debug->currentline)) * 16777619u;
}

static bool load_lookup(lua_State* vm, const char* source, size_t size)
{
    return !luaL_loadbuffer(vm, source, size, "lookup-fixture") && !lua_pcall(vm, 0, 1, 0);
}

static bool lookup_semantics(unsigned mode, unsigned& lines, unsigned& hash)
{
    lua_State* vm = luaL_newstate();
    if (!vm) return false;
    xr_lua_table_fast = mode;
    luaopen_base(vm);
    luaopen_string(vm);
    lua_settop(vm, 0);
    lookupLines = 0;
    lookupLineHash = 2166136261u;
    lua_sethook(vm, lookupHook, LUA_MASKLINE, 0);
    const bool valid = load_lookup(vm, lookupSemantics, sizeof(lookupSemantics)-1) &&
                       lua_gettop(vm) == 1 && lua_tonumber(vm, -1) == 5;
    lua_sethook(vm, NULL, 0, 0);
    lines = lookupLines;
    hash = lookupLineHash;
    if (!valid && lua_isstring(vm, -1)) record("CORDON_VM_LOOKUP_ERROR mode=%u %s\n",mode,lua_tostring(vm,-1));
    lua_close(vm);
    return valid;
}

static bool bench_lookup(lua_State* vm, u64& ticks)
{
    LARGE_INTEGER start, done;
    lua_pushvalue(vm, 1);
    QueryPerformanceCounter(&start);
    const int status = lua_pcall(vm, 0, 1, 0);
    QueryPerformanceCounter(&done);
    ticks = done.QuadPart - start.QuadPart;
    const bool valid = !status && lua_gettop(vm) == 2 && lua_tonumber(vm, -1) == 8800000;
    lua_pop(vm, 1);
    return valid;
}

static bool verify_lookup()
{
    const unsigned prior = xr_lua_table_fast;
    unsigned lines[2], hash[2];
    bool valid = lookup_semantics(0,lines[0],hash[0]) && lookup_semantics(1,lines[1],hash[1]);
    valid = valid && lines[0]>0 && lines[0]==lines[1] && hash[0]==hash[1];
    lua_State* vm[2] = {NULL, NULL};
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    for (unsigned mode=0; mode<2 && valid; ++mode) {
        vm[mode] = luaL_newstate();
        xr_lua_table_fast = mode;
        u64 warmup = 0;
        valid = vm[mode] && load_lookup(vm[mode],lookupBenchmark,sizeof(lookupBenchmark)-1) &&
                bench_lookup(vm[mode],warmup);
    }
    for (unsigned i=0; i<5 && valid; ++i) {
        u64 ticks[2] = {};
        for (unsigned j=0; j<2 && valid; ++j) {
            const unsigned mode = j^(i&1);
            xr_lua_table_fast = mode;
            valid = bench_lookup(vm[mode],ticks[mode]);
        }
        if (valid) record("CORDON_VM_LOOKUP_BENCH pair=%u hz=%I64u reference=%I64u fast=%I64u\n",
                          i,u64(frequency.QuadPart),ticks[0],ticks[1]);
    }
    for (unsigned mode=0; mode<2; ++mode) if (vm[mode]) lua_close(vm[mode]);
    xr_lua_table_fast = prior;
    record("CORDON_VM_LOOKUP_FIXTURE ok=%u lines=%u\n",unsigned(valid),lines[0]);
    return valid;
}
