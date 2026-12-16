#ifndef XR_LOG_FATAL_XBOX_H
#define XR_LOG_FATAL_XBOX_H

#ifdef _XBOX
enum xrFatalLogStatus {
    xr_fatal_log_written = 0,
    xr_fatal_log_repeated,
    xr_fatal_log_busy,
    xr_fatal_log_not_ready,
    xr_fatal_log_open_failed,
    xr_fatal_log_write_failed
};

// One process-wide best-effort snapshot; does not call the FS or log callback.
XRCORE_API xrFatalLogStatus xr_write_fatal_log_xbox(LPCSTR message);
#endif

#endif
