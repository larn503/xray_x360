#ifndef XR_ARCHIVE_FILE_REGION_H
#define XR_ARCHIVE_FILE_REGION_H

#ifdef _XBOX
// This is an early in-memory asset limit, separate from the index chunk cap.
// Large resources need an Xbox streaming reader before this can be raised.
static const unsigned int XRAY_XBOX_MAX_ARCHIVE_ASSET_BYTES = 16u * 1024u * 1024u;
static const unsigned int XRAY_XBOX_MAX_LOOSE_FILE_BYTES = 16u * 1024u * 1024u;
#endif

// Return a size only for an ordinary file that fits the in-memory Xbox reader.
inline bool xr_get_bounded_file_size(const char* path, unsigned int max_bytes,
    unsigned int* size)
{
    if (!path || !*path || !size) return false;
    HANDLE file = CreateFileA(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE) return false;
    DWORD high = 0;
    const DWORD low = GetFileSize(file, &high);
    const bool ok = !high && low != INVALID_FILE_SIZE && low <= max_bytes;
    CloseHandle(file);
    if (ok) *size = low;
    return ok;
}

// Open a separate handle per asset so parallel reads never share a file
// cursor. Reject a changed archive and any range outside its recorded size.
inline bool xr_read_archive_file_region(const char* path,
    unsigned int archive_size, unsigned int offset, unsigned int size,
    unsigned int max_bytes, unsigned char* output, const char** failure = 0)
{
    if (failure) *failure = "range";
    if (!path || !*path || size > max_bytes ||
        offset > archive_size || size > archive_size - offset ||
        (size && !output)) return false;
    HANDLE file = CreateFileA(path, GENERIC_READ,
        FILE_SHARE_READ | FILE_SHARE_WRITE, 0, OPEN_EXISTING,
        FILE_ATTRIBUTE_NORMAL, 0);
    if (file == INVALID_HANDLE_VALUE) {
        if (failure) *failure = "open";
        return false;
    }
    DWORD high = 0;
    const DWORD actual_size = GetFileSize(file, &high);
    bool ok = !high && actual_size != INVALID_FILE_SIZE &&
        actual_size == archive_size;
    if (!ok && failure) *failure = "archive_size";
    LONG seek_high = 0;
    if (ok) {
        ok = SetFilePointer(file, offset, &seek_high, FILE_BEGIN) == offset &&
            seek_high == 0;
        if (!ok && failure) *failure = "seek";
    }
    unsigned int done = 0;
    while (ok && done < size) {
        const DWORD count = size - done > 1024u * 1024u ?
            1024u * 1024u : static_cast<DWORD>(size - done);
        DWORD read = 0;
        ok = !!ReadFile(file, output + done, count, &read, 0);
        if (!ok && failure) *failure = "read";
        if (ok && read != count) {
            ok = false;
            if (failure) *failure = "short_read";
        }
        done += read;
    }
    CloseHandle(file);
    if (ok && failure) *failure = 0;
    return ok;
}

#endif
