#ifndef XR_XBOX_LOOSE_READER_INL
#define XR_XBOX_LOOSE_READER_INL

#include "xr_archive_file_region.h"
#include "xr_loose_reader_policy.h"

// CTempReader takes ownership of the allocated bytes. A changed file or an
// oversized descriptor is rejected before returning a reader.
inline IReader* xr_open_xbox_loose_reader(const char* path, u32 registered_size,
    const char** rejection = 0)
{
    const u32 maximum_size = XrLooseReaderPolicy::limit(path);
    if (rejection) *rejection = "invalid_path";
    if (!maximum_size) return 0;
    if (rejection) *rejection = "registered_size_limit";
    if (registered_size > maximum_size) return 0;
    u32 actual_size = 0;
    if (rejection) *rejection = "actual_size_query";
    if (!xr_get_bounded_file_size(path, maximum_size, &actual_size)) return 0;
    if (rejection) *rejection = "registered_size_changed";
    if (actual_size != registered_size) return 0;
    if (rejection) *rejection = "allocation";
    u8* bytes = xr_alloc<u8>(actual_size ? actual_size : 1);
    if (!bytes) return 0;
    if (rejection) *rejection = "exact_file_read";
    if (!xr_read_archive_file_region(path, actual_size, 0, actual_size,
        maximum_size, bytes)) {
        xr_free(bytes);
        return 0;
    }
    if (rejection) *rejection = 0;
    return xr_new<CTempReader>(bytes, actual_size, 0);
}

#endif
