#ifndef TSS_DEF_H
#define TSS_DEF_H

#pragma once

#ifdef _XBOX
// Engine commands: native render/sampler values remain opaque. Texture factor
// is a logical material input, never an invented native render-state enum.
struct xr_r1_state_command {
    enum kind { render_state=0, texture_stage=1, sampler_state=2, texture_factor=3 };
    u32 type,v1,v2,v3;
};
#endif
class	ENGINE_API SimulatorStates
{
private:
	struct State
	{
		u32	type;		// 0=RS, 1=TSS
		u32	v1,v2,v3;

		IC void	set_RS	(u32 a, u32 b)
		{
			type	= 0;
			v1		= a;
			v2		= b;
			v3		= 0;
		}
		IC void	set_TSS	(u32 a, u32 b, u32 c)
		{
			type	= 1;
			v1		= a;
			v2		= b;
			v3		= c;
		}
		IC void set_SAMP(u32 a, u32 b, u32 c)
		{
			type	= 2;
			v1		= a;
			v2		= b;
			v3		= c;
		}
	};
private:
	xr_vector<State>		States;
public:
	void					set_RS	(u32 a, u32 b);
	void					set_TSS	(u32 a, u32 b, u32 c);
	void					set_SAMP(u32 a, u32 b, u32 c);
	BOOL					equal	(SimulatorStates& S);
	void					clear	();
#ifdef _XBOX
    void set_texture_factor_xbox(u32 color);
    u32 command_count_xbox() const;
    bool command_xbox(u32 index,xr_r1_state_command* output) const;
	BOOL					apply_xbox(IDirect3DDevice9* device) const;
#else
	IDirect3DStateBlock9*	record	();
#endif
};
#endif
