#pragma once
#include "../session/asset_spawn_detail.h"

namespace spawn_phases {
    enum Phase {
        GameObject, ObjectIni, NativeReload, NativeReinit, ClientData, Placement, Supplies,
        BinderReload, BinderReinit, BinderSpawn, ModelFind, ModelReader, ModelLoad, ModelRegister, Count
    };

    struct Frame {
        asset_spawn_detail::PhaseCost phase[Count];
    };
}

extern "C" void xr_spawn_phase_end(spawn_phases::Phase phase,u64 start);
extern "C" void xr_spawn_phase_take(spawn_phases::Frame* out);

namespace spawn_phases {
    class Scope {
    public:
        explicit Scope(Phase phase):phase_(phase),start_(xr_asset_spawn_detail_begin()) {}
        ~Scope() { finish(); }

        void finish() {
            if (!start_) return;
            xr_spawn_phase_end(phase_,start_);
            start_=0;
        }

    private:
        Scope(const Scope&);
        Scope& operator=(const Scope&);
        Phase phase_;
        u64 start_;
    };
}
