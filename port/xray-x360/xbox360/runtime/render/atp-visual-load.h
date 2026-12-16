#pragma once

namespace atp_visual {
    enum Phase { ModelLoad, SkeletonTree, MotionBank, PaletteScan, VertexUpload, IndexUpload, ShaderCompile, Count };
    struct Cost {u64 ticks,bytes;u32 calls,samples;};
    struct Frame {Cost cost[Count];u32 fast,vs_ref,failures;};
}
extern "C" bool xr_atp_visual_begin(atp_visual::Phase phase,u64& tick);
extern "C" void xr_atp_visual_finish(atp_visual::Phase phase,u64 tick);
extern "C" void xr_atp_visual_bytes(atp_visual::Phase phase,u32 bytes);
extern "C" unsigned xr_atp_skin_palette_mode();
extern "C" void xr_atp_palette_result(bool compared,bool equal);

namespace atp_visual {
    class Scope {
    public:
        explicit Scope(Phase phase):phase_(phase),active_(xr_atp_visual_begin(phase,tick_)) {}
        ~Scope() { if (active_) xr_atp_visual_finish(phase_,tick_); }
    private:
        Scope(const Scope&);
        Scope& operator=(const Scope&);
        Phase phase_;
        u64 tick_;
        bool active_;
    };
}
