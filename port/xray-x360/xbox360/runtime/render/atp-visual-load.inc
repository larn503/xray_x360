#include "atp-visual-load.h"

namespace {
    atp_visual::Frame visual_profile;
    unsigned visual_depth[atp_visual::Count], palette_mode;
    DWORD visual_profile_thread;

    bool visual_profile_active()
    {
        return visual_profile_thread && GetCurrentThreadId()==visual_profile_thread;
    }

    void take_atp_visual(atp_visual::Frame& out)
    {
        out=visual_profile;
        ZeroMemory(&visual_profile,sizeof(visual_profile));
    }

    void print_atp_visual(const atp_visual::Frame& sample,unsigned group,unsigned index,u32 frame)
    {
        static const char* names[]={"model","skeleton","motion","palette","vertex","index","shader"};
        C_ASSERT(_countof(names)==atp_visual::Count);
        for (unsigned phase=0;phase<atp_visual::Count;++phase) {
            const atp_visual::Cost& cost=sample.cost[phase];
            if (!cost.calls) continue;
            record("CORDON_ATP_VISUAL group=%u index=%u frame=%u name=%s calls=%u samples=%u ticks=%I64u bytes=%I64u\n",
                group,index,frame,names[phase],cost.calls,cost.samples,cost.ticks,cost.bytes);
        }
        if (sample.fast || sample.vs_ref)
            record("CORDON_ATP_PALETTE group=%u index=%u frame=%u fast=%u compared=%u failures=%u\n",
                group,index,frame,sample.fast,sample.vs_ref,sample.failures);
    }
}

extern "C" bool xr_atp_visual_begin(atp_visual::Phase phase,u64& tick)
{
    if (!visual_profile_active()) return false;
    tick=0;
    if (visual_depth[phase]++==0) {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        tick=now.QuadPart;
    }
    return true;
}

extern "C" void xr_atp_visual_finish(atp_visual::Phase phase,u64 tick)
{
    atp_visual::Cost& cost=visual_profile.cost[phase];
    ++cost.calls;
    if (--visual_depth[phase]) return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    cost.ticks+=u64(now.QuadPart)-tick;
    ++cost.samples;
}

extern "C" void xr_atp_visual_bytes(atp_visual::Phase phase,u32 bytes)
{
    if (visual_profile_active()) visual_profile.cost[phase].bytes+=bytes;
}
extern "C" unsigned xr_atp_skin_palette_mode() { return palette_mode; }
extern "C" void xr_atp_palette_result(bool compared,bool equal)
{
    if (!visual_profile_active()) return;
    ++visual_profile.fast;
    visual_profile.vs_ref+=compared;
    visual_profile.failures+=!equal;
}

