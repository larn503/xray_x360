#pragma once

namespace alife_brain_trace {
    enum Kind { Human, Monster, Count };

    struct Sample {
        u64 ticks, longest;
        u32 calls, object, vertex;
    };

    struct Frame {
        Sample rows[Count];
    };

    class Scope {
    public:
        Scope(Kind kind, u32 object, u32 vertex);
        ~Scope();

    private:
        u64 start_;
        Kind kind_;
        u32 object_, vertex_;
        Scope(const Scope&);
        Scope& operator=(const Scope&);
    };
}

extern "C" void xr_alife_brain_trace_take(alife_brain_trace::Frame* out);
