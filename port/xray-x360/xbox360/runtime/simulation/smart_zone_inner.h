#pragma once
#include "script_ini_reuse.h"

namespace smart_zone_inner {
typedef unsigned __int64 Tick;

enum Phase { Lua, Transfer, EventSend, InfoLoad, InfoApply, Count };

struct Usage {
    Tick elapsed;
    unsigned calls;
};

enum { CollectorKinds=7 };

struct Sample {
    Tick elapsed, callback;
    unsigned id, frame, interval, outsideLua;
    Usage phases[Count];
    Usage collector[CollectorKinds];
    unsigned buckets;
    script_ini_reuse::Stats ini;
};

struct Window {
    unsigned calls, invalid, count, dropped;
    Sample peak;
    Sample slow[16];
};
}

extern "C" bool xr_smart_zone_inner_armed;
extern "C" smart_zone_inner::Tick xr_smart_zone_inner_enter(unsigned phase);
extern "C" void xr_smart_zone_inner_leave(unsigned phase,smart_zone_inner::Tick start);
extern "C" void xr_smart_zone_inner_begin(const char* name,smart_zone_inner::Tick threshold,bool gc,bool functions,bool iniReuse);
extern "C" bool xr_smart_zone_inner_gc_context();
extern "C" void xr_smart_zone_inner_gc_record(unsigned kind,smart_zone_inner::Tick elapsed);
extern "C" void xr_smart_zone_inner_gc_buckets(unsigned count);
extern "C" const smart_zone_inner::Window* xr_smart_zone_inner_end();

namespace smart_zone_inner {
class Scope {
    const unsigned phase;
    const Tick start;
public:
    explicit Scope(Phase value):phase(value),start(xr_smart_zone_inner_armed ? xr_smart_zone_inner_enter(value) : 0) {}
    ~Scope() { if (start) xr_smart_zone_inner_leave(phase,start); }
private:
    Scope(const Scope&);
    Scope& operator=(const Scope&);
};
}
