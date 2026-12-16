#include "../../xrCore/stdafx.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"

namespace {
    HANDLE trace_file = INVALID_HANDLE_VALUE;
    bool trace_failed = false;

    void trace(const char* format, ...)
    {
        char line[1536];
        va_list args;
        va_start(args, format);
        _vsnprintf(line, sizeof(line)-3, format, args);
        va_end(args);
        line[sizeof(line)-3] = 0;
        strcat_s(line, "\r\n");
        OutputDebugStringA(line);
        const DWORD length = static_cast<DWORD>(strlen(line));
        DWORD written = 0;
        if (trace_file == INVALID_HANDLE_VALUE ||
            !WriteFile(trace_file, line, length, &written, NULL) || written != length ||
            !FlushFileBuffers(trace_file)) trace_failed = true;
    }

    void core_log(LPCSTR text) { trace("CORE %s", text); }

    unsigned read_case()
    {
        char text[64] = {0};
        HANDLE input = CreateFileA("game:\\runtime_case.txt", GENERIC_READ,
            FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
        if (input == INVALID_HANDLE_VALUE) return 0;
        DWORD read = 0;
        ReadFile(input, text, sizeof(text)-1, &read, NULL);
        CloseHandle(input);
        if (!strncmp(text, "missing_asset", 13)) return 1;
        if (!strncmp(text, "after_graphics", 14)) return 2;
        return 0;
    }

    bool read_asset(bool missing)
    {
        IReader* reader = FS.r_open("$runtime$", missing ? "absent.bin" : "sentinel.bin");
        if (!reader) return false;
        const char expected[] = "XRAY_RUNTIME_SENTINEL_V1";
        const bool correct = reader->length() == sizeof(expected)-1 &&
            memcmp(reader->pointer(), expected, sizeof(expected)-1) == 0;
        FS.r_close(reader);
        return correct;
    }
}

int __cdecl main()
{
    trace_file = CreateFileA("game:\\runtime_trace.txt", GENERIC_WRITE,
        FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (trace_file == INVALID_HANDLE_VALUE) {
        OutputDebugStringA("XR_RUNTIME FAIL trace_open\r\n");
        return 20;
    }
    const unsigned scenario = read_case();
    trace("BOOT scenario=%u", scenario);
    Core.Params[0] = 0;
    Core._initialize("xray_runtime", core_log, TRUE, "game:\\runtime_fs.ltx");
    trace("CORE_READY memory=%u fs=%u frequency=%I64u", mem_initialized ? 1u : 0u,
        FS.m_Flags.is(CLocatorAPI::flReady) ? 1u : 0u, CPU::qpc_freq);
    int code = 0;
    unsigned frames = 0, captures = 0;
    xrRuntimeGraphics graphics;
    if (!mem_initialized || !CPU::qpc_freq || Fidentity._11 != 1.0f ||
        Didentity._44 != 1.0 || !FS.m_Flags.is(CLocatorAPI::flReady)) code = 1;
    if (!code) {
        Core._initialize("xray_runtime", core_log, FALSE);
        Core._destroy();
        if (!mem_initialized || !xr_FS || !read_asset(false)) code = 2;
        else trace("CORE_REFERENCE_OK");
    }
    if (!code && !read_asset(scenario == 1)) {
        trace("ASSET_FAILED");
        code = 3;
    }
    if (!code) {
        trace("FILESYSTEM_READ_OK");
        if (!graphics.initialize(640, 360)) {
            trace("GRAPHICS_FAILED hresult=%08X", graphics.error());
            code = 4;
        } else trace("GRAPHICS_READY width=640 height=360");
    }
    if (!code && scenario == 2) { trace("INJECTED_STOP_AFTER_GRAPHICS"); code = 7; }
    if (!code) {
        for (unsigned i = 0; i != 60; ++i) {
            const DWORD color = (i & 1) ? 0xFF905020 : 0xFF2060A0;
            DWORD pixel = 0;
            const bool capture = i == 0 || i == 59;
            if (!graphics.frame(color, capture ? &pixel : NULL)) {
                trace("FRAME_FAILED index=%u hresult=%08X", i, graphics.error());
                code = 5; break;
            }
            ++frames;
            if (capture) {
                trace("FRAME_CAPTURE index=%u pixel=%08X expected=%08X", i, pixel, color);
                if (pixel != color) { code = 6; break; }
                ++captures;
            }
            if (!(i % 15)) trace("FRAME index=%u", i);
        }
    }
    const bool graphics_clear = graphics.shutdown();
    trace("GRAPHICS_STOPPED released=%u", graphics_clear ? 1u : 0u);
    if (!graphics_clear && !code) code = 10;
    Core._destroy();
    const bool core_clear = !mem_initialized && !xr_FS && !xr_EFS &&
        !LogFile && !g_pStringContainer && !g_pSharedMemoryContainer;
    trace("CORE_STOPPED cleared=%u", core_clear ? 1u : 0u);
    if (!core_clear && !code) code = 11;
    if (trace_failed && !code) code = 12;
    trace("XR_RUNTIME %s code=%d frames=%u captures=%u core_clear=%u gpu_clear=%u",
        code ? "FAIL" : "PASS", code, frames, captures,
        core_clear ? 1u : 0u, graphics_clear ? 1u : 0u);
    // A failed final trace/close must not masquerade as a successful return.
    if (trace_failed && !code) code = 12;
    if (!CloseHandle(trace_file) && !code) code = 13;
    trace_file = INVALID_HANDLE_VALUE;
    return code;
}
