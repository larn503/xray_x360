#ifndef XR_LOG_OBSERVER_XBOX_H
#define XR_LOG_OBSERVER_XBOX_H
#ifdef _XBOX
// An optional read-only sink; the primary engine callback remains independent.
// Callbacks run under the existing log lock and must not log recursively.
LogCallback xr_native_set_log_observer(LogCallback callback);
LogCallback xr_native_primary_log_callback();
#endif
#endif
