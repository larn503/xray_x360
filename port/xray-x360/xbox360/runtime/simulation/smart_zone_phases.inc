#include "smart_zone_phases.h"

namespace smart_zone_phases {
static Window window;
static DWORD thread;
static u64 slowThreshold;

struct Active {
    CScriptBinder* binder;
    u64 before, entry, exit;
    u32 calls;
};
static Active* active;

class CallbackScope {
    Active* sample;
public:
    explicit CallbackScope(CScriptBinder* binder):sample(NULL)
    {
        if (!active || thread!=GetCurrentThreadId() || active->binder!=binder)
            return;
        if (++active->calls==1) {
            sample=active;
            sample->entry=smart_zone_profile::clock();
        }
    }

    ~CallbackScope()
    {
        if (sample)
            sample->exit=smart_zone_profile::clock();
    }
};

static bool dispatch(ISheduled* scheduled,u32 delta)
{
    if (!thread || thread!=GetCurrentThreadId() || active)
        return false;
    CSmartZone* object=dynamic_cast<CSmartZone*>(scheduled);
    if (!object)
        return false;

    const bool inner=smart_zone_inner::targetName && smart_zone_inner::arm(*object->cName());
    Active sample={object,0,0,0,0};
    const u32 id=object->ID();
    const u32 frame=Device.dwFrame;
    active=&sample;
    sample.before=smart_zone_profile::clock();
    if (inner && smart_zone_inner::functionsEnabled) {
        smart_zone_profile::Scope profile(scheduled);
        scheduled->shedule_Update(delta);
    } else {
        scheduled->shedule_Update(delta);
    }
    const u64 after=smart_zone_profile::clock();
    active=NULL;
    if (after<sample.before || sample.calls>1 ||
        (sample.calls && (sample.entry<sample.before || sample.exit<sample.entry || after<sample.exit))) {
        if (inner) smart_zone_inner::cancel();
        ++window.invalid;
        return true;
    }

    ++window.calls;
    window.callbacks+=sample.calls;
    const u64 elapsed=after-sample.before;
    if (inner) smart_zone_inner::finish(elapsed,sample.calls ? sample.exit-sample.entry : 0,id,frame,delta);
    if (elapsed<=window.peak.elapsed && elapsed<slowThreshold)
        return true;

    Event event={0};
    event.elapsed=elapsed;
    event.before=sample.calls ? sample.entry-sample.before : elapsed;
    event.callback=sample.calls ? sample.exit-sample.entry : 0;
    event.after=sample.calls ? after-sample.exit : 0;
    event.id=id;
    event.frame=frame;
    event.interval=delta;
    event.entered=sample.calls;
    const char* objectName=*object->cName();
    if (objectName) strncpy_s(event.name,objectName,_TRUNCATE);
    if (elapsed>window.peak.elapsed)
        window.peak=event;
    if (elapsed>=slowThreshold) {
        if (window.count==_countof(window.slow)) ++window.dropped;
        else window.slow[window.count++]=event;
    }
    return true;
}

static void abort()
{
    if (active && thread==GetCurrentThreadId()) {
        active=NULL;
        smart_zone_inner::cancel();
        ++window.invalid;
    }
}
}

extern "C" void xr_smart_zone_phases_begin(u64 threshold)
{
    using namespace smart_zone_phases;
    ZeroMemory(&window,sizeof(window));
    slowThreshold=threshold;
    thread=GetCurrentThreadId();
}

extern "C" const smart_zone_phases::Window* xr_smart_zone_phases_end()
{
    smart_zone_phases::thread=0;
    return &smart_zone_phases::window;
}
