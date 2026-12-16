#include "particle_action_counts.h"

static_assert(PAPI::PAScatterID+1==CordonParticleActions::types,"PAPI action ID range changed");
static volatile LONG particleActionThread;
static CordonParticleActions particleActionSample;
static unsigned particleSampler;

extern "C" void xr_begin_cordon_particle_actions(bool enable)
{
    ZeroMemory(&particleActionSample,sizeof(particleActionSample));
    particleSampler=360;
    InterlockedExchange(&particleActionThread,enable ? GetCurrentThreadId() : 0);
}

extern "C" void xr_end_cordon_particle_actions(CordonParticleActions* output)
{
    InterlockedExchange(&particleActionThread,0);
    *output=particleActionSample;
}

static bool sample_cordon_particle_actions()
{
    const DWORD owner=particleActionThread;
    if (!owner || owner!=GetCurrentThreadId()) return false;
    ++particleActionSample.updates;
    particleSampler=1664525u*particleSampler+1013904223u;
    if (particleSampler>>29) return false;
    ++particleActionSample.sampledUpdates;
    return true;
}

static void execute_sampled_particle_actions(PAPI::ParticleEffect& effect,PAPI::ParticleActions& list,float dt)
{
    for (PAPI::PAVecIt it=list.begin();it!=list.end();++it) {
        PAPI::ParticleAction* const action=*it;
        const unsigned type=action->type, count=effect.p_count;
        if (type==PAPI::PARandomAccelID) {
            const PAPI::pDomain& domain=static_cast<PAPI::PARandomAccel*>(action)->gen_acc;
            if (domain.type==PAPI::PDSphere) {
                ++particleActionSample.sphereCalls;
                particleActionSample.sphereParticles+=count;
                if (domain.radius1!=domain.radius2) {
                    ++particleActionSample.unequalSphereCalls;
                    particleActionSample.unequalSphereParticles+=count;
                }
            }
        }
        if (type<CordonParticleActions::types && it+1!=list.end()) {
            const unsigned next=it[1]->type;
            if (next<CordonParticleActions::types) ++particleActionSample.adjacent[type][next];
            if (type==PAPI::PATargetColorID && next==PAPI::PATargetSizeID) {
                ++particleActionSample.colorSizePairs;
                particleActionSample.colorSizeParticles+=count;
            }
        }
        LARGE_INTEGER begin,finish;
        QueryPerformanceCounter(&begin);
        action->Execute(&effect,dt);
        QueryPerformanceCounter(&finish);
        if (type>=CordonParticleActions::types) {
            ++particleActionSample.invalidTypes;
            continue;
        }
        CordonParticleActions::Action& entry=particleActionSample.actions[type];
        ++entry.calls;
        entry.particles+=count;
        entry.empty+=count==0;
        entry.ticks+=finish.QuadPart-begin.QuadPart;
    }
}
