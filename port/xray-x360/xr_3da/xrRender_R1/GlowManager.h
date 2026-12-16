// GlowManager.h: interface for the CGlowManager class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_GLOWMANAGER_H__EC35911F_479B_469A_845C_1A64D81D0326__INCLUDED_)
#define AFX_GLOWMANAGER_H__EC35911F_479B_469A_845C_1A64D81D0326__INCLUDED_
#pragma once

#include "..\ispatial.h"
#include "..\xr_collide_defs.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
struct xr_r1_glow_frame_stats {
    unsigned selected,tests,blocked,sprites,batches;
};
#endif

class CGlow				: public IRender_Glow, public ISpatial
{
public:
	struct {
		u32				bActive	:	1;
	}					flags		;
	float				fade		;
	ref_shader			shader		;
	u32					dwFrame		;

	Fvector				position	;
	Fvector				direction	;
	float				radius		;
	Fcolor				color		;

	// Ray-testing cache
	BOOL				bTestResult	;
	collide::ray_cache	RayCache	;
	u32					qid_pass	;
	u32					qid_total	;
public:
	CGlow();
	virtual	~CGlow();

	virtual void					set_active			(bool);
	virtual bool					get_active			();
	virtual void					set_position		(const Fvector& P);
	virtual void					set_direction		(const Fvector& P);
	virtual void					set_radius			(float			R);
	virtual void					set_texture			(LPCSTR			name);
	virtual void					set_color			(const Fcolor&	C);
	virtual void					set_color			(float r, float g, float b);
	virtual void					spatial_move		();
};

#define MAX_GlowsPerFrame	64

class CGlowManager 
{
	xr_vector<ref_glow>		Glows			;
	xr_vector<ref_glow>		Selected		;
	xr_vector<ref_glow>		SelectedToTest_2;	// 2-frames behind
	xr_vector<ref_glow>		SelectedToTest_1;	// 1-frames behind
	xr_vector<ref_glow>		SelectedToTest_0;	// 0-frames behind
	ref_geom				hGeom			;
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
    xr_vector<u16> native_shader_ids;
    xr_r1_glow_frame_stats native_frame;
#endif

	BOOL					b_hardware		;
	u32						dwTestID		;
public:
	void	add				(ref_glow	g)	;

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
    unsigned NativeLoaded() const { return Glows.size(); }
    bool NativeVerifyLoaded(unsigned sectors,u32* hash);
    void NativeBeginFrame() { ZeroMemory(&native_frame,sizeof(native_frame)); }
    const xr_r1_glow_frame_stats& NativeFrameStats() const { return native_frame; }
#endif
	void	Load			(IReader	*fs);
	void	Unload			();

	void	render_selected	();
	void	render_sw		();
	void	render_hw		();
	void	Render			();

	CGlowManager			();
	~CGlowManager			();
};

#endif // !defined(AFX_GLOWMANAGER_H__EC35911F_479B_469A_845C_1A64D81D0326__INCLUDED_)
