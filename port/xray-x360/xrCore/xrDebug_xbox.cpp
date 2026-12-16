#include "stdafx.h"
#include "log_fatal_xbox.h"

#ifdef _XBOX
#include "xr_stack_walk_xbox.h"
extern "C" void xr_append_spawn_context(char*,size_t);
XRCORE_API xrDebug Debug;

void xrDebug::backend(const char* reason, const char* expression,
    const char* argument0, const char* argument1, const char* file,
    int line, const char* function, bool& ignore_always)
{
    ignore_always = false;
    char message[2048];
    sprintf_s(message, sizeof(message),
        "XRAY FATAL: %.500s\nexpr: %.500s\narg0: %.300s\narg1: %.200s\nfile: %.300s:%d\nfunction: %.100s\n",
        reason ? reason : "", expression ? expression : "",
        argument0 ? argument0 : "", argument1 ? argument1 : "",
        file ? file : "", line, function ? function : "");
    xr_append_spawn_context(message,sizeof(message));
    OutputDebugStringA(message);
    const xrFatalLogStatus status = xr_write_fatal_log_xbox(message);
    char result[80];
    sprintf_s(result, sizeof(result), "XRAY FATAL persistence status=%u\n", unsigned(status));
    OutputDebugStringA(result);
    abort();
}

void xrDebug::fail(const char* e1, const char* file, int line,
    const char* function, bool& ignore_always)
{
    backend("assertion failed", e1, 0, 0, file, line, function, ignore_always);
}

void xrDebug::fail(const char* e1, const std::string& e2, const char* file,
    int line, const char* function, bool& ignore_always)
{
    backend("assertion failed", e1, e2.c_str(), 0, file, line,
        function, ignore_always);
}

void xrDebug::fail(const char* e1, const char* e2, const char* file,
    int line, const char* function, bool& ignore_always)
{
    backend("assertion failed", e1, e2, 0, file, line, function, ignore_always);
}

void xrDebug::fail(const char* e1, const char* e2, const char* e3,
    const char* file, int line, const char* function, bool& ignore_always)
{
    backend("assertion failed", e1, e2, e3, file, line, function, ignore_always);
}

void xrDebug::fail(const char* e1, const char* e2, const char* e3,
    const char* e4, const char* file, int line, const char* function,
    bool& ignore_always)
{
    backend(e1, e2, e3, e4, file, line, function, ignore_always);
}

void __cdecl xrDebug::fatal(const char* file, int line,
    const char* function, const char* format, ...)
{
    char message[1024];
    va_list args;
    va_start(args, format);
    _vsnprintf(message, sizeof(message) - 1, format, args);
    va_end(args);
    message[sizeof(message) - 1] = 0;
    bool ignore_always = false;
    backend("fatal error", message, 0, 0, file, line, function, ignore_always);
}

void xrDebug::do_exit(const std::string& message)
{
    bool ignore_always = false;
    backend("explicit exit", message.c_str(), 0, 0, "", 0, "do_exit", ignore_always);
}

LPCSTR xrDebug::error2string(long code)
{
    static char message[32];
    sprintf_s(message, sizeof(message), "error 0x%08lx", code);
    return message;
}

void xrDebug::error(long code, const char* expression, const char* file,
    int line, const char* function, bool& ignore_always)
{
    backend(error2string(code), expression, 0, 0, file, line,
        function, ignore_always);
}

void xrDebug::error(long code, const char* expression, const char* argument,
    const char* file, int line, const char* function, bool& ignore_always)
{
    backend(error2string(code), expression, argument, 0, file, line,
        function, ignore_always);
}
#ifdef XR_STACK_TRACE_TEST_AUDIT
namespace xr_stack_xbox {u32 reader_calls=0;}
extern "C" u32 xr_stack_trace_reader_calls_test(){return xr_stack_xbox::reader_calls;}
#endif

void LogStackTrace(LPCSTR header)
{
    // Memory::_destroy leaves the legacy ready bool set; test actual storage too.
    if(!mem_initialized||!g_pStringContainer)return;
    u32 frames[64];xr_stack_xbox::stop_reason reason=xr_stack_xbox::end_chain;
    const u32 count=xr_stack_xbox::capture(frames,64,reason);
    Msg("%.512s",header?header:"");
    for(u32 index=1;index<count;++index)
        Msg("XRAY STACK frame=%u pc=%08X",index-1,frames[index]);
    Msg("XRAY STACK count=%u terminal=%s",count?count-1:0,xr_stack_xbox::reason_name(reason));
}

#endif
