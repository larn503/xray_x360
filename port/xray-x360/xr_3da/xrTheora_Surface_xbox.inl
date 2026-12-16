#include "stdafx.h"
#include "xrTheora_Surface.h"
#include "xrTheora_Stream.h"

CTheoraSurface::CTheoraSurface()
{
    m_rgb = m_alpha = NULL;
    tm_start = tm_play = tm_total = 0;
    ready = playing = looped = FALSE;
    bShaderYUV2RGB = TRUE; // Explicit native packed-YUV surface format.
    native_paused = native_resume = false; native_error = "not_loaded";
}

CTheoraSurface::~CTheoraSurface()
{
    xr_delete(m_rgb); xr_delete(m_alpha);
}

bool CTheoraSurface::NativeAbort(const char* reason)
{
    native_error = reason;
    xr_delete(m_rgb); xr_delete(m_alpha);
    ready = playing = looped = FALSE;
    native_paused = native_resume = false;
    tm_start = tm_play = tm_total = 0;
    return false;
}

BOOL CTheoraSurface::Valid() { return ready; }

void CTheoraSurface::Reset()
{
    if (m_rgb) {
        m_rgb->Reset();
        if (strcmp(m_rgb->NativeError(), "ok")) { NativeAbort(m_rgb->NativeError()); return; }
    }
    if (m_alpha) {
        m_alpha->Reset();
        if (strcmp(m_alpha->NativeError(), "ok")) { NativeAbort(m_alpha->NativeError()); return; }
    }
    tm_play = 0;
}

void CTheoraSurface::Play(BOOL repeat, u32 time)
{
    if (!ready) { native_error = "not_loaded"; return; }
    Reset(); if (!ready) return;
    tm_start = time; looped = repeat; playing = TRUE;
    native_paused = native_resume = false; native_error = "ok";
}

void CTheoraSurface::Pause(BOOL pause)
{
    if (!ready) { native_error = "not_loaded"; return; }
    if (pause && playing) {
        playing = FALSE; native_paused = true; native_resume = false;
    } else if (!pause && native_paused) {
        playing = TRUE; native_paused = false; native_resume = true;
    }
    native_error = native_paused ? "paused" : "ok";
}

void CTheoraSurface::Stop()
{
    playing = FALSE; native_paused = native_resume = false;
    if (ready) Reset();
    if (ready) native_error = "stopped";
}

BOOL CTheoraSurface::Update(u32 time)
{
    if (!ready) { native_error = "not_loaded"; return FALSE; }
    if (!playing) { native_error = native_paused ? "paused" : "stopped"; return FALSE; }
    if (native_resume) { tm_start = time - tm_play; native_resume = false; }
    u32 elapsed = time - tm_start;
    if (elapsed >= 0x80000000u) { native_error = "clock_before_start"; return FALSE; }
    if (elapsed >= tm_total) {
        if (!looped) { Stop(); return FALSE; }
        elapsed %= tm_total;
        tm_start = time - elapsed;
        Reset(); if (!ready) return FALSE;
    }
    tm_play = elapsed;
    bool redraw = !!m_rgb->Decode(tm_play);
    if (!redraw && strcmp(m_rgb->NativeError(), "unchanged")) return NativeAbort(m_rgb->NativeError());
    if (m_alpha) {
        const bool alpha = !!m_alpha->Decode(tm_play);
        if (!alpha && strcmp(m_alpha->NativeError(), "unchanged")) return NativeAbort(m_alpha->NativeError());
        redraw = redraw || alpha;
    }
    native_error = redraw ? "ok" : "unchanged";
    return redraw;
}

BOOL CTheoraSurface::Load(const char* fname)
{
    if (ready) { native_error = "already_loaded"; return FALSE; }
    if (!fname || !*fname || strlen(fname) >= sizeof(string_path) - 7) return NativeAbort("filename");
    const char* ext = strrchr(fname, '.');
    if (!ext || stricmp(ext, ".ogm")) return NativeAbort("extension");
    m_rgb = xr_new<CTheoraStream>();
    if (!m_rgb->Load(fname)) return NativeAbort(m_rgb->NativeError());
    string_path alpha;strcpy_s(alpha, sizeof(alpha), fname);
    alpha[ext - fname] = 0;strcat_s(alpha, sizeof(alpha), "#alpha.ogm");
    if (FS.exist(alpha)) {
        m_alpha = xr_new<CTheoraStream>();
        if (!m_alpha->Load(alpha)) return NativeAbort(m_alpha->NativeError());
        const theora_info& r = m_rgb->t_info;const theora_info& a = m_alpha->t_info;
        if (r.width != a.width || r.height != a.height || r.frame_width != a.frame_width ||
            r.frame_height != a.frame_height || r.offset_x != a.offset_x || r.offset_y != a.offset_y ||
            r.fps_numerator != a.fps_numerator || r.fps_denominator != a.fps_denominator ||
            r.pixelformat != a.pixelformat || m_rgb->native_frames != m_alpha->native_frames ||
            m_rgb->tm_total != m_alpha->tm_total) return NativeAbort("alpha_metadata_mismatch");
    }
    tm_total = m_rgb->tm_total;
    if (!tm_total) return NativeAbort("zero_duration");
    tm_start = tm_play = 0;playing = looped = FALSE;
    native_paused = native_resume = false;
    ready = TRUE;native_error = "ok";return TRUE;
}

u32 CTheoraSurface::Width(bool real)
{
    if (!ready) return 0;
    return real ? m_rgb->t_info.frame_width : btwPow2_Ceil(m_rgb->t_info.frame_width);
}

u32 CTheoraSurface::Height(bool real)
{
    if (!ready) return 0;
    return real ? m_rgb->t_info.frame_height : btwPow2_Ceil(m_rgb->t_info.frame_height);
}

BOOL CTheoraSurface::NativeDecompressChecked(u32* data, u32 pitch, u32 capacity, int& count)
{
    count = 0;
    if (!ready || !m_rgb || !m_rgb->CurrentFrame()->y || (m_alpha && !m_alpha->CurrentFrame()->y)) {
        native_error = "frame_not_decoded";return FALSE;
    }
    const u32 width = Width(true), height = Height(true);
    if (!data || pitch < width || pitch > 8192 || u64(pitch) * height > capacity ||
        u64(pitch) * height > 0x7fffffffu) { native_error = "destination_bounds";return FALSE; }
    const theora_info& info = m_rgb->t_info;
    const yuv_buffer& rgb = *m_rgb->CurrentFrame();
    const yuv_buffer* alpha = m_alpha ? m_alpha->CurrentFrame() : NULL;
    const unsigned uv_x = info.pixelformat == OC_PF_444 ? 1 : 2;
    const unsigned uv_y = info.pixelformat == OC_PF_420 ? 2 : 1;
    // Native stream validated pointers, complete dimensions, and signed strides.
    // Apply the legacy API's upper-left visible rectangle to every plane.
    const float alpha_scale = 0.256788f + 0.504129f + 0.097906f;
    for (u32 y = 0; y < height; ++y) {
        const unsigned row = info.offset_y + y;
        const unsigned char* py = rgb.y + int(row) * rgb.y_stride;
        const unsigned char* pu = rgb.u + int(row / uv_y) * rgb.uv_stride;
        const unsigned char* pv = rgb.v + int(row / uv_y) * rgb.uv_stride;
        const unsigned char* pa = alpha ? alpha->y + int(row) * alpha->y_stride : NULL;
        for (u32 x = 0; x < width; ++x) {
            const unsigned column = info.offset_x + x;
            const int a = pa ? clampr(iFloor(float(int(pa[column]) - 16) / alpha_scale), 0, 255) : 255;
            data[y * pitch + x] = (u32(a) << 24) | (u32(py[column]) << 16) |
                (u32(pu[column / uv_x]) << 8) | u32(pv[column / uv_x]);
        }
    }
    count = int(pitch * height);native_error = "ok";return TRUE;
}

void CTheoraSurface::DecompressFrame(u32* data, u32 padding, int& count)
{
    const u64 pitch = u64(Width(true)) + padding;
    const u64 capacity = pitch * Height(true);
    if (pitch > 8192 || capacity > 0x7fffffffu ||
        !NativeDecompressChecked(data, u32(pitch), u32(capacity), count))
        ::Debug.fatal(DEBUG_INFO, "THEORA_SURFACE_DECOMPRESS reason=%s", NativeError());
}
