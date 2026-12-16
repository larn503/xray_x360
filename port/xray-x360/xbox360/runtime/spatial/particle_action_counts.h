#pragma once

struct CordonParticleActions {
    enum { types = 32 };
    struct Action {
        u64 calls, particles, empty, ticks;
    } actions[types];
    u32 adjacent[types][types];
    u64 updates, sampledUpdates, colorSizePairs, colorSizeParticles, invalidTypes;
    u64 sphereCalls, sphereParticles, unequalSphereCalls, unequalSphereParticles;
};

extern "C" void xr_begin_cordon_particle_actions(bool enable);
extern "C" void xr_end_cordon_particle_actions(CordonParticleActions* output);
