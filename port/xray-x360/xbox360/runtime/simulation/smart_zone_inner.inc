#include "smart_zone_inner.h"

extern "C" { bool xr_smart_zone_inner_armed=false; }

namespace smart_zone_inner {
static Window window;
static const char* targetName;
static Tick threshold;
static DWORD profileThread;
static Sample sample;
static unsigned depth[Count];
static bool broken, collectorEnabled, functionsEnabled, iniEnabled;

static bool arm(const char* objectName)
{
    if (!targetName || !objectName || strcmp(objectName,targetName))
        return false;
    ZeroMemory(&sample,sizeof(sample));
    ZeroMemory(depth,sizeof(depth));
    broken=false;
    xr_script_ini_begin(iniEnabled);
    xr_smart_zone_inner_armed=true;
    return true;
}

static void cancel()
{
    if (xr_smart_zone_inner_armed && profileThread==GetCurrentThreadId()) {
        xr_script_ini_end();
        xr_smart_zone_inner_armed=false;
        ++window.invalid;
    }
}

static void finish(Tick elapsed,Tick callback,unsigned id,unsigned frame,unsigned interval)
{
    sample.ini=xr_script_ini_end();
    xr_smart_zone_inner_armed=false;
    for (unsigned i=0;i<Count;++i)
        if (depth[i] || sample.phases[i].elapsed>elapsed) broken=true;
    if (broken) {
        ++window.invalid;
        return;
    }
    ++window.calls;
    sample.elapsed=elapsed;
    sample.callback=callback;
    sample.id=id;
    sample.frame=frame;
    sample.interval=interval;
    if (window.peak.elapsed<elapsed)
        window.peak=sample;
    if (elapsed>=threshold) {
        if (window.count==_countof(window.slow)) ++window.dropped;
        else window.slow[window.count++]=sample;
    }
}
}

extern "C" smart_zone_inner::Tick xr_smart_zone_inner_enter(unsigned phase)
{
    using namespace smart_zone_inner;
    if (!xr_smart_zone_inner_armed || GetCurrentThreadId()!=profileThread)
        return 0;
    if (phase==Transfer && !depth[Lua]) ++sample.outsideLua;
    ++depth[phase];
    ++sample.phases[phase].calls;
    return smart_zone_profile::clock();
}

extern "C" void xr_smart_zone_inner_leave(unsigned phase,smart_zone_inner::Tick start)
{
    using namespace smart_zone_inner;
    if (!xr_smart_zone_inner_armed || GetCurrentThreadId()!=profileThread)
        return;
    if (!depth[phase]) { broken=true; return; }
    if (--depth[phase]==0)
        sample.phases[phase].elapsed+=smart_zone_profile::clock()-start;
}

extern "C" bool xr_smart_zone_inner_gc_context()
{
    using namespace smart_zone_inner;
    return collectorEnabled && xr_smart_zone_inner_armed && GetCurrentThreadId()==profileThread;
}

extern "C" void xr_smart_zone_inner_gc_record(unsigned kind,smart_zone_inner::Tick elapsed)
{
    using namespace smart_zone_inner;
    if (kind>=CollectorKinds || !xr_smart_zone_inner_gc_context())
        return;
    sample.collector[kind].elapsed+=elapsed;
    ++sample.collector[kind].calls;
}

extern "C" void xr_smart_zone_inner_gc_buckets(unsigned count)
{
    smart_zone_inner::sample.buckets+=count;
}

extern "C" void xr_smart_zone_inner_begin(const char* name,smart_zone_inner::Tick slow,bool gc,bool functions,bool iniReuse)
{
    using namespace smart_zone_inner;
    ZeroMemory(&window,sizeof(window));
    profileThread=GetCurrentThreadId();
    threshold=slow;
    targetName=name;
    collectorEnabled=gc;
    functionsEnabled=functions;
    iniEnabled=iniReuse;
}

extern "C" const smart_zone_inner::Window* xr_smart_zone_inner_end()
{
    using namespace smart_zone_inner;
    cancel();
    targetName=NULL;
    collectorEnabled=false;
    functionsEnabled=false;
    iniEnabled=false;
    profileThread=0;
    return &window;
}
