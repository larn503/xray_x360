#include "../../xr_3da/stdafx.h"
#include "../../xr_3da/xr_runtime_graphics_xbox.h"
#include "../../xr_3da/xrRender_R1/static_scene_xbox.h"

int __cdecl main()
{
    // First integration checkpoint exercises actual resource/backend lifetime.
    // It is deliberately not reported as a loaded scene yet.
    Core._initialize("xray_scene", NULL, TRUE, "game:\\runtime_fs.ltx");
    xrRuntimeGraphics graphics;
    xrR1StaticScene scene;
    int code = 0;
    if (!graphics.initialize(640, 360)) code = 1;
    else {
        IDirect3DDevice9* device = NULL;
        // Expose only a borrowed handle; native graphics retains ownership.
        device = graphics.device_handle();
        if (!scene.initialize(device, 640, 360)) code = 2;
        if (!code && !graphics.frame(0xFF203040, NULL)) code = 3;
    }
    if (!scene.shutdown() && !code) code = 4;
    if (!graphics.shutdown() && !code) code = 5;
    Core._destroy();
    char result[128];
    sprintf_s(result, sizeof(result), "R1_RESOURCE_LIFETIME %s code=%d core_clear=%u\r\n",
        code ? "FAIL" : "PASS", code,
        !mem_initialized && !xr_FS && !xr_EFS && !LogFile ? 1u : 0u);
    OutputDebugStringA(result);
    HANDLE output = CreateFileA("game:\\scene_result.txt", GENERIC_WRITE,
        FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    DWORD written = 0;
    if (output == INVALID_HANDLE_VALUE) return 20;
    const bool saved = WriteFile(output, result, static_cast<DWORD>(strlen(result)), &written, NULL) &&
        written == strlen(result) && FlushFileBuffers(output);
    CloseHandle(output);
    return saved ? code : 21;
}
