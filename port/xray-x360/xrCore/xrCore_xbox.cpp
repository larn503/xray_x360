#include "stdafx.h"

#ifdef _XBOX
XRCORE_API xrCore Core;

namespace {
    u32 core_references = 0;
}

// Native title paths and QPC replace PC module/COM/x87 setup. Params may be
// supplied by the title before its first initialization; static Core starts
// with an empty command line. The supported filesystem is the existing XDK
// loose/archive reader, configured explicitly by fs_fname.
void xrCore::_initialize(LPCSTR application, LogCallback callback, BOOL init_fs,
    LPCSTR fs_fname)
{
    R_ASSERT(application && application[0]);
    strcpy_s(ApplicationName, application);
    if (!core_references) {
        R_ASSERT2(!mem_initialized && !xr_FS && !xr_EFS && !LogFile,
            "xrCore Xbox requires sole ownership of its services");
        strcpy_s(ApplicationPath, "game:\\");
        strcpy_s(WorkingPath, "game:\\");
        strcpy_s(UserName, "Player");
        strcpy_s(CompName, "Xbox360");
        Memory._initialize(FALSE);
        InitLog();
        SetLogCB(callback);
        _initialize_cpu();
        xr_FS = xr_new<CLocatorAPI>();
        xr_EFS = xr_new<EFS_Utils>();
        // Reset the process-wide log policy even for init_fs=FALSE/reuse.
        CreateLog(TRUE);
    }
    SetLogCB(callback);
    if (init_fs && !FS.m_Flags.is(CLocatorAPI::flReady)) {
        FS._initialize(CLocatorAPI::flScanAppRoot, NULL, fs_fname);
        EFS._initialize();
    }
    ++core_references;
    Msg("xrCore Xbox initialized references=%u fs=%u", core_references,
        FS.m_Flags.is(CLocatorAPI::flReady) ? 1u : 0u);
}

void xrCore::_destroy()
{
    R_ASSERT2(core_references != 0, "Unbalanced xrCore Xbox destruction");
    if (--core_references) return;
    Msg("xrCore Xbox shutdown");
    // CLocatorAPI::_destroy closes/flushes the log before releasing its paths.
    FS._destroy();
    EFS._destroy();
    xr_delete(xr_EFS);
    xr_delete(xr_FS);
    SetLogCB(NULL);
    Memory._destroy();
}
#endif
