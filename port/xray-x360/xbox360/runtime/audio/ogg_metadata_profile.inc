#include "ogg_metadata.h"

namespace {
    bool ogg_inspection_active;
    xr_ogg_sample ogg_metadata_frame;
    xr_ogg_sample ogg_metadata_total;

    void ogg_profile_count(xr_ogg_ticks xr_ogg_sample::* field)
    {
        ++(ogg_metadata_frame.*field);
        ++(ogg_metadata_total.*field);
    }
}

extern "C" xr_ogg_ticks xr_ogg_stage_begin()
{
    if (GetCurrentThreadId()!=xr_archive_audio_thread) return 0;
    return ogg_inspection_active ? asset_spawn_clock() : 0;
}

extern "C" void xr_ogg_stage_end(xr_ogg_phase phase,xr_ogg_ticks start)
{
    if (!start) return;
    const xr_ogg_ticks elapsed=asset_spawn_clock()-start;
    ogg_metadata_frame.ticks[phase]+=elapsed;
    ogg_metadata_total.ticks[phase]+=elapsed;
}

extern "C" void xr_ogg_setup_event(xr_ogg_setup_kind event)
{
    if (event==xr_ogg_setup_hit) ogg_profile_count(&xr_ogg_sample::setup_hits);
    else if (event==xr_ogg_setup_miss) ogg_profile_count(&xr_ogg_sample::setup_misses);
    else ogg_profile_count(&xr_ogg_sample::setup_reopens);
}

extern "C" void xr_ogg_metadata_bypassed()
{
    ogg_profile_count(&xr_ogg_sample::bypassed);
}

extern "C" void xr_ogg_metadata_take(xr_ogg_sample* out)
{
    *out=ogg_metadata_frame;
    ZeroMemory(&ogg_metadata_frame,sizeof(ogg_metadata_frame));
}

extern "C" void xr_ogg_metadata_total(xr_ogg_sample* out)
{
    *out=ogg_metadata_total;
}
