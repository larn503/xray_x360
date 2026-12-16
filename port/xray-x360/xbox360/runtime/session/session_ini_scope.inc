namespace script_ini_reuse {
static SessionStats session;
static DWORD sessionThread;
static unsigned sessionMode;
static bool ownedByBinder;
}

extern "C" void xr_script_ini_configure(unsigned mode)
{
    using namespace script_ini_reuse;
    ZeroMemory(&session,sizeof(session));
    sessionMode=mode;
    sessionThread=mode ? GetCurrentThreadId() : 0;
}

extern "C" bool xr_script_ini_enter_binder()
{
    using namespace script_ini_reuse;
    if (!sessionMode || thread || GetCurrentThreadId()!=sessionThread)
        return false;
    xr_script_ini_begin(sessionMode==2);
    ownedByBinder=true;
    return true;
}

extern "C" void xr_script_ini_leave_binder()
{
    using namespace script_ini_reuse;
    if (!ownedByBinder || GetCurrentThreadId()!=sessionThread)
        return;
    const bool abandoned=pending!=NULL;
    const Stats scope=xr_script_ini_end();
    ownedByBinder=false;
    if (abandoned) ++session.aborted;
    if (!scope.requests) return;
    ++session.scopes;
    session.requests+=scope.requests;
    session.reads+=scope.reads;
    session.hits+=scope.copies;
    session.rejected+=scope.rejected;
    session.ticks+=scope.ticks;
    if (scope.bytes>session.peakBytes) session.peakBytes=scope.bytes;
}

extern "C" void xr_script_ini_abort_binder()
{
    using namespace script_ini_reuse;
    if (!ownedByBinder || GetCurrentThreadId()!=sessionThread)
        return;
    ++session.aborted;
    xr_script_ini_end();
    ownedByBinder=false;
}

extern "C" script_ini_reuse::SessionStats xr_script_ini_session_stats()
{
    return script_ini_reuse::session;
}
