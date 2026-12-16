#pragma once

#ifdef _XBOX

typedef void (*xr_xbox_save_name_callback)(void* owner, const char* text);

bool xr_xbox_request_save_name(void* owner, const char* current, unsigned capacity,
                              xr_xbox_save_name_callback callback);
void xr_xbox_cancel_save_name(void* owner);
void xr_xbox_autosave_name(char* result, size_t capacity);

#endif
