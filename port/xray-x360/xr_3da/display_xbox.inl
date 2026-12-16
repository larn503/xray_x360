// Xbox frame presentation and optional compact statistics, owned by device.cpp.
#include "GameFont.h"

Flags32 xr_performance_xbox;
// CUIComboBox::Undo passes the token ID to SetSelectedIDX.
u32 xr_frame_limit_xbox = 1;

namespace xr_display {
static u32 applied = u32(-1);
static LONGLONG frequency, deadline, sample;
static unsigned frames;
static char label[80];

static LONGLONG clock_ticks()
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

static void render()
{
    const u32 limit = xr_frame_limit_xbox == 0 ? 30 : (xr_frame_limit_xbox == 1 ? 60 : 0);
    if (applied != limit) {
        LARGE_INTEGER hz;
        QueryPerformanceFrequency(&hz);
        frequency = hz.QuadPart;
        XVIDEO_MODE mode = {};
        XGetVideoMode(&mode);
        const bool sync = mode.RefreshRate >= 59.f && mode.RefreshRate <= 61.f;
        const DWORD interval = !sync || !limit ? D3DPRESENT_INTERVAL_IMMEDIATE :
            (limit == 30 ? D3DPRESENT_INTERVAL_TWO : D3DPRESENT_INTERVAL_ONE);
        CHK_DX(HW.pDevice->SetRenderState(D3DRS_PRESENTINTERVAL, interval));
        applied = limit;
        sample = deadline = 0;
        Msg("XBOX_DISPLAY output=%ux%u wide=%d hd=%d interlace=%d hz=%.2f buffer=%ux%u limit=%u interval=%u",
            mode.dwDisplayWidth, mode.dwDisplayHeight, mode.fIsWideScreen, mode.fIsHiDef,
            mode.fIsInterlaced, mode.RefreshRate, Device.dwWidth, Device.dwHeight, applied, interval);
    }
    if (!xr_performance_xbox.test(1) || !Device.Statistic || !Device.Statistic->pFont) {
        sample = 0;
        return;
    }
    const LONGLONG now = clock_ticks();
    if (!sample || now - sample >= frequency) {
        MEMORYSTATUS mem = {};
        mem.dwLength = sizeof(mem);
        GlobalMemoryStatus(&mem);
        const float freeMiB = mem.dwAvailPhys / 1048576.f;
        if (sample)
            sprintf_s(label, sizeof(label), "%.1f FPS  %.1f MiB free", double(frames)*frequency/(now-sample), freeMiB);
        else
            sprintf_s(label, sizeof(label), "-- FPS  %.1f MiB free", freeMiB);
        sample = now;
        frames = 0;
    }
    ++frames;
    CGameFont& font = *Device.Statistic->pFont;
    const float previous = font.GetHeight();
    font.SetHeightI(.033f);
    font.SetAligment(CGameFont::alRight);
    const float x = Device.dwWidth * .94f, y = Device.dwHeight * .06f;
    font.SetColor(0xff000000);
    font.Out(x+2, y+2, "%s", label);
    font.SetColor(0xffffffff);
    font.Out(x, y, "%s", label);
    font.SetAligment(CGameFont::alLeft);
    font.SetHeight(previous);
    font.OnRender();
}

// Present may already have waited for vblank. Sleep only the remaining whole
// milliseconds. Keep fractional time, but never catch up a missed frame in bursts.
static void pace()
{
    if (!applied || !frequency) return;
    const LONGLONG now = clock_ticks();
    const LONGLONG period = frequency / applied;
    if (!deadline || now >= deadline + frequency / 500) {
        deadline = now + period;
        return;
    }
    if (deadline > now) {
        const DWORD ms = DWORD((deadline-now)*1000/frequency);
        if (ms) Sleep(ms);
    }
    deadline += period;
}
}
