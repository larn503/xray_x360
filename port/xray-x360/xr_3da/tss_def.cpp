#include "stdafx.h"
#pragma hdrstop

#include "tss_def.h"
#ifdef _XBOX
#include "r_texture_stage_xbox.h"
#endif

#ifndef _XBOX
IDirect3DStateBlock9* SimulatorStates::record	()
{
	CHK_DX(HW.pDevice->BeginStateBlock());
	for (u32 it=0; it<States.size(); it++)
	{
		State& S	= States[it];
		switch (S.type)
		{
		case 0:	CHK_DX(HW.pDevice->SetRenderState		((D3DRENDERSTATETYPE)S.v1,S.v2));				break;
		case 1: CHK_DX(HW.pDevice->SetTextureStageState	(S.v1,(D3DTEXTURESTAGESTATETYPE)S.v2,S.v3));	break;
		case 2: 
			{
				CHK_DX(HW.pDevice->SetSamplerState		(S.v1,
														(D3DSAMPLERSTATETYPE)S.v2,
														((D3DSAMPLERSTATETYPE)S.v2==D3DSAMP_MAGFILTER&&S.v3==D3DTEXF_ANISOTROPIC)?D3DTEXF_LINEAR:S.v3));
			}break;
		}
	}
	IDirect3DStateBlock9*	SB = 0;
	CHK_DX	(HW.pDevice->EndStateBlock(&SB));
	return	SB;
}
#else
BOOL SimulatorStates::apply_xbox(IDirect3DDevice9* device) const
{
	if (!device) return FALSE;
	for (u32 it=0; it<States.size(); ++it) {
		if (States[it].type != 0 && States[it].type != 2) return FALSE;
		if (States[it].type == 2 &&
			!xr_r1_texture_stage_valid_xbox(States[it].v1)) return FALSE;
	}
	for (u32 it=0; it<States.size(); ++it)
	{
		const State& state = States[it];
		switch (state.type)
		{
		case 0:
			{
				// The recorder uses 0xff for true; Xbox D3D expects BOOL 1.
				u32 value = state.v2;
				if (state.v1 == D3DRS_ZWRITEENABLE ||
					state.v1 == D3DRS_ALPHABLENDENABLE ||
					state.v1 == D3DRS_ALPHATESTENABLE)
					value = value ? TRUE : FALSE;
				if (FAILED(device->SetRenderState(
					(D3DRENDERSTATETYPE)state.v1, value))) return FALSE;
			} break;
		case 2:
			if (FAILED(device->SetSamplerState(state.v1, (D3DSAMPLERSTATETYPE)state.v2,
				(state.v2 == D3DSAMP_MAGFILTER && state.v3 == D3DTEXF_ANISOTROPIC) ?
				D3DTEXF_LINEAR : state.v3))) return FALSE;
			break;
		default: return FALSE;
		}
	}
	return TRUE;
}
#endif

void	SimulatorStates::set_RS	(u32 a, u32 b)
{
	// Search duplicates
	for (int t=0; t<int(States.size()); t++)
	{
		State& S	= States[t];
		if ((0==S.type)&&(a==S.v1)) {
			States.erase(States.begin()+t);
			break;
		}
	}

	// Register
	State		st;
	st.set_RS	(a,b);
	States.push_back(st);
}

void	SimulatorStates::set_TSS	(u32 a, u32 b, u32 c)
{
	// Search duplicates
	for (int t=0; t<int(States.size()); t++)
	{
		State& S	= States[t];
		if ((1==S.type)&&(a==S.v1)&&(b==S.v2)) {
			States.erase(States.begin()+t);
			break;
		}
	}

	// Register
	State		st;
	st.set_TSS	(a,b,c);
	States.push_back(st);
}

void	SimulatorStates::set_SAMP	(u32 a, u32 b, u32 c)
{
	// Search duplicates
	for (int t=0; t<int(States.size()); t++)
	{
		State& S	= States[t];
		if ((2==S.type)&&(a==S.v1)&&(b==S.v2)) {
			States.erase(States.begin()+t);
			break;
		}
	}

	// Register
	State		st;
	st.set_SAMP	(a,b,c);
	States.push_back(st);
}

BOOL	SimulatorStates::equal	(SimulatorStates& S)
{
	if (States.size()!=S.States.size())												return FALSE;
	if (States.empty()) return TRUE;
	if (0!=memcmp(&*States.begin(),&*S.States.begin(),States.size()*sizeof(State))) return FALSE;
	return TRUE;
}

void	SimulatorStates::clear	()
{
	States.clear();
}
#ifdef _XBOX
void SimulatorStates::set_texture_factor_xbox(u32 color)
{
    for(u32 i=0;i<States.size();++i) {
        if(States[i].type==xr_r1_state_command::texture_factor) {
            States.erase(States.begin()+i);break;
        }
    }
    State state;state.type=xr_r1_state_command::texture_factor;
    state.v1=color;state.v2=0;state.v3=0;States.push_back(state);
}

u32 SimulatorStates::command_count_xbox() const
{
    return u32(States.size());
}

bool SimulatorStates::command_xbox(u32 index,xr_r1_state_command* output) const
{
    if(!output||index>=States.size())return false;
    const State& state=States[index];
    const xr_r1_state_command command={state.type,state.v1,state.v2,state.v3};
    *output=command;return true;
}
#endif
