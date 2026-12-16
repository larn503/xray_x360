#include "r1-bind-spike.inc"

namespace r1_bind_spike {
namespace {
    Sample sample;
    bool fences, has_marker;
    DWORD marker;
    u32 last_frame, waiting_at_start;
    u64 threshold_ticks;

    void begin_bind_frame()
    {
        if (last_frame == Device.dwFrame)
            return;
        last_frame = Device.dwFrame;
        ++sample.frames;
        waiting_at_start = 0;
        if (fences) {
            if (has_marker && HW.pDevice->IsFencePending(marker)) {
                ++sample.prior_pending;
                waiting_at_start = 1;
            }
            marker = HW.pDevice->InsertFence();
            has_marker = true;
            ++sample.fence_total;
        }
    }
}
}

extern "C" void xr_bind_spike_config(bool sample_fences)
{
    r1_bind_spike::fences = sample_fences;
}

extern "C" void xr_bind_spike_reset()
{
    using namespace r1_bind_spike;
    ZeroMemory(&sample,sizeof(sample));
    last_frame = u32(-1);
    has_marker = false;
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    threshold_ticks = frequency.QuadPart/1000;
}

extern "C" void xr_bind_spike_read(r1_bind_spike::Sample* out)
{
    *out = r1_bind_spike::sample;
}

void __stdcall CTexture::apply_normal(u32 stage)
{
    using namespace r1_bind_spike;
    u64 start = dds_timing::dds_scope_start();
    if (start && last_frame != Device.dwFrame) {
        begin_bind_frame();
        start = dds_timing::dds_scope_start();
    }
    CHK_DX(HW.pDevice->SetTexture(stage,pSurface));
    if (!start)
        return;

    const u64 elapsed = dds_timing::finish_dds_scope(dds_timing::DeviceBind,start,0);
    ++sample.calls;
    if (elapsed >= threshold_ticks)
        ++sample.threshold_count;
    if (elapsed <= sample.peak_ticks)
        return;
    sample.peak_ticks = elapsed;
    sample.frame = Device.dwFrame;
    sample.stage = stage;
    sample.peak_fence_waiting_at_start = waiting_at_start;
    sample.peak_fence_pending_at_return = fences && HW.pDevice->IsFencePending(marker);
    strncpy_s(sample.texture,sizeof(sample.texture),*cName,_TRUNCATE);
}
