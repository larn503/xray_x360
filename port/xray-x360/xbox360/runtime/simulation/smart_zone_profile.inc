// Included only in the Xbox script binder.
#include "smart_zone_profile.h"

namespace smart_zone_profile {
struct Frame {
    u64 start, children;
    u32 symbol;
};

static Window window;
static DWORD profileThread;
static lua_State* activeState;
static Frame stack[128];
static Time sample[maxSymbols];
static u32 depth;
static bool broken;

static u64 clock() {
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

static void add(Time& time,u64 elapsed,u64 exclusive) {
    time.total+=elapsed;
    time.exclusive+=exclusive;
    if (time.max<elapsed) time.max=elapsed;
    ++time.calls;
}

static u32 identify(lua_State* state,lua_Debug* event) {
    if (!lua_getinfo(state,"S",event) || event->linedefined<0 || !event->source) return 0;
    const char* base=event->source;
    for (const char* p=base;*p;++p)
        if (*p=='/' || *p=='\\') base=p+1;
    if (*base=='@' || *base=='=') ++base;
    char source[sizeof(window.symbols[0].source)];
    strncpy_s(source,base,_TRUNCATE);
    for (u32 i=2;i<window.count;++i)
        if (window.symbols[i].line==event->linedefined && !strcmp(window.symbols[i].source,source)) return i;
    if (window.count==maxSymbols) { ++window.overflow; return 1; }
    const u32 id=window.count++;
    strcpy_s(window.symbols[id].source,source);
    window.symbols[id].line=event->linedefined;
    return id;
}

static void hook(lua_State* state,lua_Debug* event) {
    if (state!=activeState) return;
    const u64 begin=clock();
    const u64 now=begin-window.hookTicks;
    ++window.events;
    if (!broken && event->event==LUA_HOOKCALL) {
        if (depth==_countof(stack)) {
            broken=true;
        } else {
            Frame& frame=stack[depth++];
            frame.start=now;
            frame.children=0;
            frame.symbol=identify(state,event);
        }
    } else if (!broken && (event->event==LUA_HOOKRET || event->event==LUA_HOOKTAILRET)) {
        if (!depth) {
            broken=true;
        } else {
            const Frame& frame=stack[--depth];
            const u64 elapsed=now-frame.start;
            if (elapsed<frame.children) broken=true;
            else {
                add(sample[frame.symbol],elapsed,elapsed-frame.children);
                if (depth) stack[depth-1].children+=elapsed;
            }
        }
    }
    window.hookTicks+=clock()-begin;
}

class Scope {
    lua_State* state;
    u64 start,hooksAtStart;
    u32 objectId;
public:
    explicit Scope(ISheduled* scheduled):state(NULL),start(0),hooksAtStart(0),objectId(0) {
        if (!profileThread || profileThread!=GetCurrentThreadId() || activeState) return;
        CSmartZone* object=dynamic_cast<CSmartZone*>(scheduled);
        if (!object) return;
        lua_State* lua=ai().script_engine().lua();
        if (!lua || lua_gethook(lua)) { ++window.skipped; return; }
        ZeroMemory(sample,sizeof(sample));
        objectId=object->ID();
        depth=0;
        broken=false;
        hooksAtStart=window.hookTicks;
        state=activeState=lua;
        lua_sethook(state,hook,LUA_MASKCALL|LUA_MASKRET,0);
        start=clock();
    }
    ~Scope() {
        if (!state || activeState!=state) return;
        const u64 elapsed=clock()-start;
        const bool ownHook=lua_gethook(state)==hook;
        if (ownHook) lua_sethook(state,NULL,0,0);
        activeState=NULL;
        if (depth || broken || !ownHook || elapsed<window.hookTicks-hooksAtStart) {
            ++window.invalid;
            return;
        }
        const u64 adjusted=elapsed-(window.hookTicks-hooksAtStart);
        window.total+=adjusted;
        ++window.calls;
        const bool peak=window.worst<adjusted;
        if (peak) {
            window.worst=adjusted;
            window.worstObject=objectId;
            window.worstFrame=Device.dwFrame;
        }
        for (u32 i=0;i<window.count;++i) {
            Symbol& symbol=window.symbols[i];
            const Time& value=sample[i];
            symbol.total.total+=value.total;
            symbol.total.exclusive+=value.exclusive;
            if (symbol.total.max<value.max) symbol.total.max=value.max;
            symbol.total.calls+=value.calls;
            if (peak) symbol.peak=value;
        }
    }
private:
    Scope(const Scope&);
    Scope& operator=(const Scope&);
};
}

#include "smart_zone_inner.inc"
#include "smart_zone_phases.inc"

extern "C" void xr_smart_zone_profile_begin() {
    using namespace smart_zone_profile;
    ZeroMemory(&window,sizeof(window));
    window.count=2;
    strcpy_s(window.symbols[0].source,"[native]");
    strcpy_s(window.symbols[1].source,"[other]");
    window.symbols[0].line=window.symbols[1].line=-1;
    profileThread=GetCurrentThreadId();
}

extern "C" const smart_zone_profile::Window* xr_smart_zone_profile_end() {
    smart_zone_profile::profileThread=0;
    return &smart_zone_profile::window;
}

extern "C" bool xr_smart_zone_collecting() {
    return smart_zone_profile::profileThread!=0 || smart_zone_phases::thread!=0;
}

extern "C" void xr_smart_zone_dispatch(ISheduled* object,u32 dt) {
    if (smart_zone_phases::dispatch(object,dt)) return;
    smart_zone_profile::Scope profile(object);
    object->shedule_Update(dt);
}

extern "C" void xr_smart_zone_abort() {
    xr_script_ini_abort_binder();
    smart_zone_phases::abort();
    using namespace smart_zone_profile;
    if (!activeState) return;
    if (lua_gethook(activeState)==hook) lua_sethook(activeState,NULL,0,0);
    activeState=NULL;
    ++window.invalid;
}
