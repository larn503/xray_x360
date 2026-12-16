#pragma once

// Included by the test entry inside its anonymous namespace, after record().
class DeferredCaptureQueue {
    enum { slots_per_format = 16, byte_limit = 120 * 1024 * 1024,
        readback_headroom = 32 * 1024 * 1024, bmp_header = 54 };

    template <class Pixel>
    struct Entry {
        xr_vector<Pixel> pixels;
        char path[128];
        u32 width, height;
    };

    Entry<u32> color[slots_per_format];
    Entry<DWORD> depth[slots_per_format];
    u32 color_count, depth_count, retained_bytes;

    template <class Pixel>
    bool stage(Entry<Pixel>* entries, u32& count, const char* path, xr_vector<Pixel>& pixels,
        u32 width, u32 height)
    {
        if (count == slots_per_format || pixels.empty() ||
            pixels.capacity() > (byte_limit - retained_bytes) / sizeof(Pixel))
            return false;
        Entry<Pixel>& entry = entries[count];
        if (strcpy_s(entry.path, sizeof(entry.path), path))
            return false;
        retained_bytes += u32(pixels.capacity() * sizeof(Pixel));
        entry.pixels.swap(pixels);
        entry.width = width;
        entry.height = height;
        ++count;
        return true;
    }

    static void little_endian(u8* target, u32 value)
    {
        for (u32 byte = 0; byte < 4; ++byte)
            target[byte] = u8(value >> (byte * 8));
    }

    template <class Pixel>
    bool persist(Entry<Pixel>* entries, u32 count, xr_vector<u8>& bmp, u32 cycle, bool write_files)
    {
        bool all_written = true;
        for (u32 i = 0; i < count; ++i) {
            Entry<Pixel>& entry = entries[i];
            if (write_files) {
                DWORD bytes = DWORD(entry.pixels.size() * sizeof(Pixel));
                const void* data = &entry.pixels[0];
                if (entry.width) {
                    // Same bottom-up BGRA layout as the synchronous BMP writer.
                    u8* const file = &bmp[0];
                    memset(file, 0, bmp_header);
                    file[0] = 'B';
                    file[1] = 'M';
                    little_endian(file + 2, bmp_header + bytes);
                    little_endian(file + 10, bmp_header);
                    little_endian(file + 14, 40);
                    little_endian(file + 18, entry.width);
                    little_endian(file + 22, entry.height);
                    file[26] = 1;
                    file[28] = 32;
                    little_endian(file + 34, bytes);
                    for (u32 y = 0; y < entry.height; ++y) {
                        const Pixel* from = &entry.pixels[(entry.height - 1 - y) * entry.width];
                        u8* to = file + bmp_header + y * entry.width * 4;
                        for (u32 x = 0; x < entry.width; ++x)
                            little_endian(to + x * 4, from[x]);
                    }
                    bytes += bmp_header;
                    data = file;
                }
                const HANDLE file = CreateFileA(entry.path, GENERIC_WRITE, FILE_SHARE_READ, NULL,
                    CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
                DWORD written = 0;
                DWORD error = ERROR_SUCCESS;
                bool ok = file != INVALID_HANDLE_VALUE;
                if (ok) {
                    ok = WriteFile(file, data, bytes, &written, NULL) != 0;
                    if (!ok)
                        error = GetLastError();
                    if (!CloseHandle(file) && ok) {
                        error = GetLastError();
                        ok = false;
                    }
                } else {
                    error = GetLastError();
                }
                ok = ok && written == bytes;
                all_written = all_written && ok;
                record("CAPTURE_FILE cycle=%u ok=%u bytes=%u written=%u error=%u path=%s\n",
                    cycle, ok ? 1u : 0u, u32(bytes), u32(written), u32(error), entry.path);
            }
            xr_vector<Pixel>().swap(entry.pixels);
        }
        return all_written;
    }

public:
    DeferredCaptureQueue() : color_count(0), depth_count(0), retained_bytes(0) {}

    bool memory_ready(u32 cycle) const
    {
        MEMORYSTATUS memory;
        ZeroMemory(&memory, sizeof(memory));
        memory.dwLength = sizeof(memory);
        GlobalMemoryStatus(&memory);
        const bool ok = memory.dwAvailPhys >= byte_limit + readback_headroom;
        record("CAPTURE_RESERVE cycle=%u available=%u budget=%u headroom=%u ok=%u\n",
            cycle, u32(memory.dwAvailPhys), u32(byte_limit), u32(readback_headroom), ok ? 1u : 0u);
        return ok;
    }

    bool stage_color(const char* path, xr_vector<u32>& pixels, u32 width, u32 height)
    {
        return width == 1280 && height == 720 && stage(color, color_count, path, pixels, width, height);
    }

    bool stage_depth(const char* path, xr_vector<DWORD>& pixels)
    {
        return stage(depth, depth_count, path, pixels, 0, 0);
    }

    bool drain(u32 cycle, bool completed, LONGLONG frequency, double& seconds)
    {
        LARGE_INTEGER begin, end;
        QueryPerformanceCounter(&begin);
        const bool complete = completed && color_count == slots_per_format && depth_count == slots_per_format;
        record("CAPTURE_DRAIN_BEGIN cycle=%u color=%u depth=%u retained=%u write=%u\n",
            cycle, color_count, depth_count, retained_bytes, complete ? 1u : 0u);
        bool color_written;
        {
            xr_vector<u8> bmp;
            if (complete)
                bmp.resize(bmp_header + 1280 * 720 * 4);
            color_written = persist(color, color_count, bmp, cycle, complete);
        }
        xr_vector<u8> unused;
        const bool depth_written = persist(depth, depth_count, unused, cycle, complete);
        const bool ok = complete && color_written && depth_written;
        color_count = depth_count = retained_bytes = 0;
        QueryPerformanceCounter(&end);
        seconds = double(end.QuadPart - begin.QuadPart) / double(frequency);
        record("CAPTURE_DRAIN_END cycle=%u ok=%u seconds=%.9g\n", cycle, ok ? 1u : 0u, seconds);
        return ok;
    }
};
