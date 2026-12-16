#pragma once
#ifdef _XBOX
class SimulatorStates;
// Only the real RS/SAMP commands reach Xenos here. Logical FF commands are
// consumed by CResourceManager::ApplyLegacyPass_xbox at the actual draw.
bool xr_r1_apply_ff_states_xbox(const SimulatorStates& states,IDirect3DDevice9* device);
#endif
