#include "spawn-resources.h"

namespace {
    DWORD resource_profile_thread;
    spawn_resources::Frame resource_profile;
    unsigned resource_depth[spawn_resources::Count];

    u64 resource_lua_bytes()
    {
        lua_State* state=g_ai_space?g_ai_space->script_engine().lua():NULL;
        return state ? u64(lua_gc(state,LUA_GCCOUNT,0))*1024 : 0;
    }

    bool lua_resource_phase(spawn_resources::Phase phase)
    {
        return phase>=spawn_resources::LuaReload;
    }

    spawn_resources::Snapshot resource_snapshot(spawn_resources::Phase phase)
    {
        xr_native_core_stats core;
        xr_native_core_memory_snapshot(core);
        spawn_resources::Snapshot snapshot={core.live_bytes,lua_resource_phase(phase)?resource_lua_bytes():u64(0)};
        return snapshot;
    }

    void take_spawn_resources(spawn_resources::Frame& out)
    {
        out=resource_profile;
        ZeroMemory(&resource_profile,sizeof(resource_profile));
    }

    void print_spawn_resources(const spawn_resources::Frame& sample,unsigned group,unsigned index,u32 frame)
    {
        static const char* names[]={"model_base","model_copy","motion_load","sound_source","lua_reload","lua_reinit","lua_spawn"};
        C_ASSERT(_countof(names)==spawn_resources::Count);
        for (unsigned phase=0;phase<spawn_resources::Count;++phase) {
            const spawn_resources::Cost& cost=sample.cost[phase];
            if (!cost.calls) continue;
            record("CORDON_SPAWN_RESOURCE group=%u index=%u frame=%u name=%s calls=%u sampled=%u core_delta=%I64d lua_delta=%I64d core_growth=%I64u lua_growth=%I64u\n",
                group,index,frame,names[phase],cost.calls,cost.sampled,cost.core_delta,cost.lua_delta,cost.core_growth,cost.lua_growth);
        }
    }
}

extern "C" bool xr_spawn_resources_begin(spawn_resources::Phase phase,spawn_resources::Snapshot& snapshot)
{
    if (!resource_profile_thread || GetCurrentThreadId()!=resource_profile_thread) return false;
    if (resource_depth[phase]++==0) snapshot=resource_snapshot(phase);
    return true;
}

extern "C" void xr_spawn_resources_finish(spawn_resources::Phase phase,const spawn_resources::Snapshot& before)
{
    spawn_resources::Cost& cost=resource_profile.cost[phase];
    ++cost.calls;
    if (--resource_depth[phase]) return;
    const spawn_resources::Snapshot after=resource_snapshot(phase);
    const s64 core=s64(after.core)-s64(before.core), lua=s64(after.lua)-s64(before.lua);
    ++cost.sampled;
    cost.core_delta+=core;
    cost.lua_delta+=lua;
    if (core>0) cost.core_growth+=u64(core);
    if (lua>0) cost.lua_growth+=u64(lua);
}


