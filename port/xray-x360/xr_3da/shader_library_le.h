#ifndef XR_SHADER_LIBRARY_LE_H
#define XR_SHADER_LIBRARY_LE_H
#include "../xrCore/xrCore.h"

struct xr_shader_library_info {
    unsigned int constants, matrices, blenders, properties, editor_names;
};

// No registration, scripts, source writes or cursor changes. Requires live Core
// for scoped name-index allocations. Output is committed only on success.
bool xr_preflight_shader_library_bytes(const unsigned char* bytes, unsigned int size,
    xr_shader_library_info* output, const char** error);
bool xr_preflight_shader_library_le(IReader* reader,
    xr_shader_library_info* output, const char** error);
#endif
