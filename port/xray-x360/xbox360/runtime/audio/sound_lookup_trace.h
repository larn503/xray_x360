#pragma once

class CSoundRender_Core;

namespace sound_lookup {
    struct Frame {
        u64 ticks;
        u32 calls, hits, comparisons, indexed, fallback, mismatches;
    };
}

extern "C" unsigned xr_sound_lookup_mode;
extern "C" void xr_sound_lookup_enable(bool enabled);
extern "C" void xr_sound_lookup_begin_session();
extern "C" void xr_sound_lookup_end_session(sound_lookup::Frame* out);
extern "C" void xr_sound_lookup_take(sound_lookup::Frame* frame);
extern "C" void xr_sound_lookup_reset(const CSoundRender_Core* owner);
extern "C" void xr_sound_lookup_audit_totals(u32* checks, u32* mismatches);
