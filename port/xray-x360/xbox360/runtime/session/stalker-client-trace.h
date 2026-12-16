#pragma once

namespace stalker_client_trace {
    enum Phase { BeforeBase, Inherited, Physics, Sight, Step, Weapon,
        MonsterSetup, MonsterBase, MonsterCallbacks, MonsterSound, MonsterNetwork,
        MonsterMovement, MonsterTransform, MonsterController, Count };
    extern bool enabled;
    extern u64 current[Count];

    class Scope {
        bool active;
        Phase phase;
        u64 start;

        static u64 now()
        {
            LARGE_INTEGER tick;
            QueryPerformanceCounter(&tick);
            return tick.QuadPart;
        }

    public:
        explicit Scope(Phase initial=BeforeBase) : active(enabled), phase(initial), start(active ? now() : 0) {}

        ~Scope()
        {
            if (active)
                current[phase] += now() - start;
        }

        void next(Phase next_phase)
        {
            if (!active)
                return;
            const u64 end = now();
            current[phase] += end - start;
            start = end;
            phase = next_phase;
        }
    };
}
