#pragma once

namespace atp_motion {
    enum Phase { Preflight, Definitions, Records, RotationDecode, RotationPool, TranslationPool, Count };
    struct Cost { u64 ticks; u32 calls; };
    struct Frame { Cost cost[Count]; };
}
extern "C" u64 xr_atp_motion_begin();
extern "C" void xr_atp_motion_finish(atp_motion::Phase phase,u64 begin);

namespace atp_motion {
    class Scope {
    public:
        explicit Scope(Phase phase):phase_(phase),start_(xr_atp_motion_begin()) {}
        ~Scope() { finish(); }
        void finish() { if (start_) { xr_atp_motion_finish(phase_,start_); start_=0; } }
    private:
        Scope(const Scope&);
        Scope& operator=(const Scope&);
        Phase phase_;
        u64 start_;
    };
}
