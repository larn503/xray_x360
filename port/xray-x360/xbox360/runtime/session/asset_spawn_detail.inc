#include "asset_spawn_detail.h"

namespace {
    DWORD asset_spawn_thread;
    asset_spawn_detail::Frame asset_spawn_frame;

    u64 asset_spawn_clock()
    {
        LARGE_INTEGER tick;
        QueryPerformanceCounter(&tick);
        return tick.QuadPart;
    }

    void collect_wave_time(const asset_spawn_detail::Open& source)
    {
        asset_spawn_detail::Open& total=asset_spawn_frame.audio;
        total.ticks+=source.ticks;
        total.lookup+=source.lookup;
        total.reader+=source.reader;
        total.vorbis+=source.vorbis;
        total.bytes+=source.bytes;
        total.files+=source.files;
        total.streamed+=source.streamed;
    }
}

extern "C" void xr_asset_spawn_detail_enable(bool enabled)
{
    asset_spawn_thread=enabled ? GetCurrentThreadId() : 0;
    ZeroMemory(&asset_spawn_frame,sizeof(asset_spawn_frame));
}

extern "C" u64 xr_asset_spawn_detail_begin()
{
    return asset_spawn_thread && GetCurrentThreadId()==asset_spawn_thread ? asset_spawn_clock() : 0;
}

extern "C" void xr_asset_spawn_detail_end(unsigned phase,u64 start)
{
    asset_spawn_detail::PhaseCost& cost=asset_spawn_frame.phase[phase];
    cost.ticks+=asset_spawn_clock()-start;
    ++cost.calls;
}

extern "C" void xr_asset_spawn_detail_take(asset_spawn_detail::Frame* out)
{
    *out=asset_spawn_frame;
    ZeroMemory(&asset_spawn_frame,sizeof(asset_spawn_frame));
}
