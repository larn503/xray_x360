#include "atp-motion-load.h"

namespace {
    bool motion_profile_active;
    atp_motion::Frame motion_profile;

    void take_atp_motion(atp_motion::Frame& out)
    {
        out=motion_profile;
        ZeroMemory(&motion_profile,sizeof(motion_profile));
    }

    void print_atp_motion(const atp_motion::Frame& sample,unsigned group,unsigned index,u32 frame)
    {
        static const char* names[]={"preflight","definitions","records","rotation_decode","rotation_pool","translation_pool"};
        C_ASSERT(_countof(names)==atp_motion::Count);
        for (unsigned phase=0;phase<atp_motion::Count;++phase) {
            const atp_motion::Cost& cost=sample.cost[phase];
            if (!cost.calls) continue;
            record("CORDON_ATP_MOTION group=%u index=%u frame=%u name=%s calls=%u ticks=%I64u\n",
                group,index,frame,names[phase],cost.calls,cost.ticks);
        }
    }
}

extern "C" u64 xr_atp_motion_begin()
{
    if (!motion_profile_active || !visual_profile_active()) return 0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}
extern "C" void xr_atp_motion_finish(atp_motion::Phase phase,u64 begin)
{
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    motion_profile.cost[phase].ticks+=u64(now.QuadPart)-begin;
    ++motion_profile.cost[phase].calls;
}
