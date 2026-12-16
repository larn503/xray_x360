#include "stdafx.h"
#pragma hdrstop

#ifdef _XBOX
#include "ResourceManager.h"

SState* CResourceManager::_CreateState(SimulatorStates& state_code)
{
    for (u32 index = 0; index < v_states.size(); ++index)
        if (v_states[index]->state_code.equal(state_code))
            return v_states[index];

    SState* state = xr_new<SState>();
    state->dwFlags |= xr_resource_flagged::RF_REGISTERED;
    state->state = NULL;
    state->state_code = state_code;
    v_states.push_back(state);
    return state;
}

void CResourceManager::_DeleteState(const SState* state)
{
    if (!(state->dwFlags & xr_resource_flagged::RF_REGISTERED)) return;
    xr_vector<SState*>::iterator item = v_states.begin();
    for (; item != v_states.end(); ++item) {
        if (*item == state) {
            v_states.erase(item);
            return;
        }
    }
    Msg("! ERROR: Failed to find compiled state");
}
#endif
