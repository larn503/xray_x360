#pragma once

namespace script_ini_reuse {
struct SessionStats {
    unsigned scopes, requests, reads, hits, rejected, peakBytes, aborted;
    unsigned __int64 ticks;
};

struct Stats {
    unsigned requests, reads, copies, eligible, rejected, bytes;
    unsigned __int64 ticks, readTicks, copyTicks;
};
}

extern "C" void xr_script_ini_begin(bool reuse);
extern "C" script_ini_reuse::Stats xr_script_ini_end();
extern "C" bool xr_script_ini_fixture();
extern "C" void xr_script_ini_configure(unsigned mode);
extern "C" bool xr_script_ini_enter_binder();
extern "C" void xr_script_ini_leave_binder();
extern "C" void xr_script_ini_abort_binder();
extern "C" script_ini_reuse::SessionStats xr_script_ini_session_stats();

namespace script_ini_reuse {
class BinderScope {
    const bool owns;
public:
    BinderScope():owns(xr_script_ini_enter_binder()) {}
    ~BinderScope() { if (owns) xr_script_ini_leave_binder(); }
private:
    BinderScope(const BinderScope&);
    BinderScope& operator=(const BinderScope&);
};
}
