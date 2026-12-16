#pragma once

namespace cell_shader_pair {
    enum Mode { Off, Control, Use, Verify };
    struct Stats {
        u64 scopes, native, generated, repeated, skipped, checked, mismatch;
        u64 native_ticks, generated_ticks;
        u32 depth;
    };
    extern Mode mode;
    extern bool measure_calls;
    void begin();
    void end();

    class Scope {
        const bool enabled;
        Scope(const Scope&);
        Scope& operator=(const Scope&);
    public:
        explicit Scope(bool allowed) : enabled(allowed && mode!=Off) { if (enabled) begin(); }
        ~Scope() { if (enabled) end(); }
    };
}

extern "C" void xr_cell_shader_snapshot(cell_shader_pair::Stats& out);
