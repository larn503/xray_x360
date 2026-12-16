#pragma once

namespace spawn_resources {
    enum Phase { ModelBase, ModelCopy, MotionLoad, SoundLoad, LuaReload, LuaReinit, LuaSpawn, Count };

    struct Snapshot {
        u64 core, lua;
    };

    struct Cost {
        u32 calls, sampled;
        s64 core_delta, lua_delta;
        u64 core_growth, lua_growth;
    };

    struct Frame {
        Cost cost[Count];
    };
}
extern "C" bool xr_spawn_resources_begin(spawn_resources::Phase phase,spawn_resources::Snapshot& snapshot);
extern "C" void xr_spawn_resources_finish(spawn_resources::Phase phase,const spawn_resources::Snapshot& snapshot);

namespace spawn_resources {
    class Scope {
    public:
        explicit Scope(Phase phase):phase_(phase),active_(xr_spawn_resources_begin(phase,snapshot_)) {}
        ~Scope() { if (active_) xr_spawn_resources_finish(phase_,snapshot_); }
    private:
        Scope(const Scope&);
        Scope& operator=(const Scope&);
        Phase phase_;
        Snapshot snapshot_;
        bool active_;
    };
}
