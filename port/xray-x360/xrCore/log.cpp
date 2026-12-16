#include "stdafx.h"
#pragma hdrstop

#include <time.h>
#include "resource.h"
#include "log.h"
#ifdef _XBOX
#include "log_fatal_xbox.h"
#include "log_observer_xbox.h"
#endif

extern BOOL					LogExecCB		= TRUE;
static string_path			logFName		= "engine.log";
static BOOL 				no_log			= TRUE;
#ifdef PROFILE_CRITICAL_SECTIONS
	static xrCriticalSection	logCS(MUTEX_PROFILE_ID(log));
#else // PROFILE_CRITICAL_SECTIONS
	static xrCriticalSection	logCS;
#endif // PROFILE_CRITICAL_SECTIONS
xr_vector<shared_str>*		LogFile			= NULL;
static LogCallback			LogCB			= 0;
#ifdef _XBOX
static LogCallback native_log_observer = 0;
LogCallback xr_native_set_log_observer(LogCallback callback)
{
    logCS.Enter();
    LogCallback prior = native_log_observer;
    native_log_observer = callback;
    logCS.Leave();
    return prior;
}
LogCallback xr_native_primary_log_callback()
{
    logCS.Enter();
    LogCallback callback = LogCB;
    logCS.Leave();
    return callback;
}
static volatile LONG fatal_log_ready = 0;
static volatile LONG fatal_log_attempted = 0;

static bool fatal_write_bytes(HANDLE file, LPCSTR text)
{
    const DWORD length = DWORD(strlen(text));
    DWORD written = 0;
    return !length || (WriteFile(file, text, length, &written, NULL) && written == length);
}

xrFatalLogStatus xr_write_fatal_log_xbox(LPCSTR message)
{
    if (InterlockedCompareExchange(&fatal_log_attempted, 1, 0))
        return xr_fatal_log_repeated;
    // Static initialization/shutdown failures may precede the mutex lifetime.
    if (!InterlockedCompareExchange(&fatal_log_ready, 0, 0))
        return xr_fatal_log_not_ready;
    if (!logCS.TryEnter())
        return xr_fatal_log_busy;
    xrFatalLogStatus status = xr_fatal_log_not_ready;
    if (InterlockedCompareExchange(&fatal_log_ready, 0, 0) && !no_log && LogFile && xr_FS && FS.m_Flags.is(CLocatorAPI::flReady)) {
        // Avoid FS.w_open, allocation and callbacks while diagnosing failures.
        HANDLE file = CreateFileA(logFName, GENERIC_WRITE, FILE_SHARE_READ,
            NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
        status = xr_fatal_log_open_failed;
        if (file != INVALID_HANDLE_VALUE) {
            bool good = true;
            for (u32 index = 0; good && index < LogFile->size(); ++index) {
                LPCSTR line = *((*LogFile)[index]);
                good = fatal_write_bytes(file, line ? line : "") && fatal_write_bytes(file, "\r\n");
            }
            good = good && fatal_write_bytes(file, message ? message : "") &&
                fatal_write_bytes(file, "\r\nXRAY FATAL snapshot complete\r\n");
            const BOOL flushed = FlushFileBuffers(file);
            const BOOL closed = CloseHandle(file);
            status = good && flushed && closed ? xr_fatal_log_written : xr_fatal_log_write_failed;
        }
    }
    logCS.Leave();
    return status;
}
#endif

void FlushLog			(LPCSTR file_name)
{
	if (no_log)
		return;

	logCS.Enter			();
	
	IWriter				*f = FS.w_open(file_name);
    if (f) {
        for (u32 it=0; it<LogFile->size(); it++)	{
			LPCSTR		s	= *((*LogFile)[it]);
			f->w_string	(s?s:"");
		}
        FS.w_close		(f);
    }

	logCS.Leave			();
}

void FlushLog			()
{
	FlushLog		(logFName);
}

#ifdef _XBOX
void xr_checkpoint_log_xbox()
{
    if (!InterlockedCompareExchange(&fatal_log_ready, 0, 0))
        return;

    Log("XBOX_LOG_CHECKPOINT reason=deactivate");
    FlushLog();

    // The Guide may leave the title without running its shutdown path.
    HANDLE file = CreateFileA(logFName, GENERIC_WRITE, FILE_SHARE_READ,
        NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (file == INVALID_HANDLE_VALUE) {
        OutputDebugStringA("XRAY: Cannot reopen the log for a Guide checkpoint.\n");
        return;
    }
    const BOOL flushed = FlushFileBuffers(file);
    const BOOL closed = CloseHandle(file);
    if (!flushed || !closed)
        OutputDebugStringA("XRAY: Cannot finish the Guide log checkpoint.\n");
}
#endif

void AddOne				(const char *split) 
{
	if(!LogFile)		
						return;

	logCS.Enter			();

#ifdef DEBUG
	OutputDebugString	(split);
	OutputDebugString	("\n");
#endif

//	DUMP_PHASE;
	{
		shared_str			temp = shared_str(split);
//		DUMP_PHASE;
		LogFile->push_back	(temp);
	}

	//exec CallBack
	if (LogExecCB&&LogCB)LogCB(split);
#ifdef _XBOX
    if (LogExecCB && native_log_observer && native_log_observer != LogCB)
        native_log_observer(split);
#endif

	logCS.Leave				();
}

void Log				(const char *s) 
{
	int		i,j;
	char	split[1024];

	for (i=0,j=0; s[i]!=0; i++) {
		if (s[i]=='\n') {
			split[j]=0;	// end of line
			if (split[0]==0) { split[0]=' '; split[1]=0; }
			AddOne(split);
			j=0;
		} else {
			split[j++]=s[i];
		}
	}
	split[j]=0;
	AddOne(split);
}

void __cdecl Msg		( const char *format, ...)
{
	va_list mark;
	string1024	buf;
	va_start	(mark, format );
	int sz		= _vsnprintf(buf, sizeof(buf)-1, format, mark ); buf[sizeof(buf)-1]=0;
    va_end		(mark);
	if (sz)		Log(buf);
}

void Log				(const char *msg, const char *dop) {
	char buf[1024];

	if (dop)	sprintf_s(buf,sizeof(buf),"%s %s",msg,dop);
	else		sprintf_s(buf,sizeof(buf),"%s",msg);

	Log		(buf);
}

void Log				(const char *msg, u32 dop) {
	char buf[1024];

	sprintf_s	(buf,sizeof(buf),"%s %d",msg,dop);
	Log			(buf);
}

void Log				(const char *msg, int dop) {
	char buf[1024];

	sprintf_s	(buf, sizeof(buf),"%s %d",msg,dop);
	Log		(buf);
}

void Log				(const char *msg, float dop) {
	char buf[1024];

	sprintf_s	(buf, sizeof(buf),"%s %f",msg,dop);
	Log		(buf);
}

void Log				(const char *msg, const Fvector &dop) {
	char buf[1024];

	sprintf_s	(buf,sizeof(buf),"%s (%f,%f,%f)",msg,dop.x,dop.y,dop.z);
	Log		(buf);
}

void Log				(const char *msg, const Fmatrix &dop)	{
	char	buf	[1024];

	sprintf_s	(buf,sizeof(buf),"%s:\n%f,%f,%f,%f\n%f,%f,%f,%f\n%f,%f,%f,%f\n%f,%f,%f,%f\n",msg,dop.i.x,dop.i.y,dop.i.z,dop._14_
																				,dop.j.x,dop.j.y,dop.j.z,dop._24_
																				,dop.k.x,dop.k.y,dop.k.z,dop._34_
																				,dop.c.x,dop.c.y,dop.c.z,dop._44_);
	Log		(buf);
}

void LogWinErr			(const char *msg, long err_code)	{
	Msg					("%s: %s",msg,Debug.error2string(err_code)	);
}

void SetLogCB			(LogCallback cb)
{
	LogCB				= cb;
}

LPCSTR log_name			()
{
	return				(logFName);
}

void InitLog()
{
	R_ASSERT			(LogFile==NULL);
	LogFile				= xr_new< xr_vector<shared_str> >();
}

void CreateLog			(BOOL nl)
{
#ifdef _XBOX
    InterlockedExchange(&fatal_log_ready, 0);
#endif
    no_log				= nl;
	strconcat			(sizeof(logFName),logFName,Core.ApplicationName,"_",Core.UserName,".log");
	if (FS.path_exist("$logs$"))
		FS.update_path	(logFName,"$logs$",logFName);
	if (!no_log){
        IWriter *f		= FS.w_open	(logFName);
        if (f==NULL){
#ifdef _XBOX
        OutputDebugStringA("XRAY: Can't create log file.");
#else
        	MessageBox	(NULL,"Can't create log file.","Error",MB_ICONERROR);
#endif
        	abort();
        }
        FS.w_close		(f);
    }
	LogFile->reserve		(128);
#ifdef _XBOX
    InterlockedExchange(&fatal_log_ready, !no_log && xr_FS && FS.m_Flags.is(CLocatorAPI::flReady) ? 1 : 0);
#endif
}

void CloseLog(void)
{
#ifdef _XBOX
    InterlockedExchange(&fatal_log_ready, 0);
#endif
	FlushLog		();
 	LogFile->clear	();
	xr_delete		(LogFile);
}
