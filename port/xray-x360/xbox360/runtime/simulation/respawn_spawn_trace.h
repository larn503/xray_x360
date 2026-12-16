#pragma once

namespace respawn_spawn_trace {
    enum Phase { Respawn, Create, Release, Brain, Choose, Enabled, Suitable, Movement, ClientSpawn, Count };

    struct Cost {
        u64 ticks;
        u32 calls;
    };

    struct Frame {
        Cost phase[Count];
    };

    bool profiling_respawn();

    class Scope {
    public:
        explicit Scope(Phase phase);
        ~Scope();

    private:
        Scope(const Scope&);
        Scope& operator=(const Scope&);
        Phase phase_;
        u64 start_;
    };
}

extern "C" void xr_respawn_spawn_trace_enable(bool enabled);
extern "C" void xr_respawn_spawn_trace_take(respawn_spawn_trace::Frame* out);
