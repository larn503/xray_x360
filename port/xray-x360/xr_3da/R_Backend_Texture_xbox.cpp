#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "r_texture_stage_xbox.h"

void CBackend::Invalidate	()
{
	pRT[0]						= NULL;
	pRT[1]						= NULL;
	pRT[2]						= NULL;
	pRT[3]						= NULL;
	pZB							= NULL;

	decl						= NULL;
	vb							= NULL;
	ib							= NULL;
	vb_stride					= 0;
    ff_geometry_xbox=NULL;

	state						= NULL;
	ps							= NULL;
	vs							= NULL;
	ctable						= NULL;
	xforms.unmap();

	T							= NULL;
	M							= NULL;
	C							= NULL;

	colorwrite_mask				= u32(-1);
	// XDK D3DCULL_NONE is zero, also the static storage initial value.
	// Force the first caller to apply its mode to the actual device.
	cull_mode = u32(-1);

	for (u32 ps_it =0; ps_it<16;)	textures_ps	[ps_it++]	= 0;
	for (u32 vs_it =0; vs_it< 5;)	textures_vs	[vs_it++]	= 0;
#ifdef _EDITOR
	for (u32 m_it =0; m_it< 8;)		matrices	[m_it++]	= 0;
#endif
}

void CBackend::set_Textures			(STextureList* _T)
{
#ifdef _XBOX
	const bool valid_stages = xr_r1_texture_stages_valid_xbox(_T);
	R_ASSERT2(valid_stages, "Xbox R1 texture stage is outside backend cache");
	if (!valid_stages) return;
#endif
	if (T == _T)	return;
	T				= _T;
	bool used_ps[16] = { false };
	bool used_vs[5] = { false };
	STextureList::iterator	_it		= _T->begin	();
	STextureList::iterator	_end	= _T->end	();
	for (; _it!=_end; _it++)
	{
		std::pair<u32,ref_texture>&		loader	=	*_it;
		u32			load_id		= loader.first		;
		CTexture*	load_surf	= &*loader.second	;
		if (load_id<256)		{
			// ordinary pixel surface
			used_ps[load_id] = true;
			if (textures_ps[load_id]!=load_surf)	{
				textures_ps[load_id]	= load_surf			;
#ifdef DEBUG
				stat.textures			++;
#endif
				if (load_surf)			{
					PGO					(Msg("PGO:tex%d:%s",load_id,load_surf->cName.c_str()));
					load_surf->bind		(load_id);
//					load_surf->Apply	(load_id);
				} else CHK_DX(HW.pDevice->SetTexture(load_id, NULL));
			}
		} else {
			// d-map or vertex	
			u32		load_id_remapped	= load_id-256;
			used_vs[load_id_remapped] = true;
			if (textures_vs[load_id_remapped]!=load_surf)	{
				textures_vs[load_id_remapped]	= load_surf			;
#ifdef DEBUG
				stat.textures	++;
#endif
				if (load_surf)	{
					PGO					(Msg("PGO:tex%d:%s",load_id,load_surf->cName.c_str()));
					load_surf->bind		(load_id);
//					load_surf->Apply	(load_id);
				} else CHK_DX(HW.pDevice->SetTexture(load_id, NULL));
			}
		}
	}

	// Clear every previously bound stage absent from the new list, including 0.
	for (u32 ps_it = 0; ps_it < 16; ++ps_it) if (!used_ps[ps_it] && textures_ps[ps_it]) {
		textures_ps[ps_it] = NULL;
		CHK_DX(HW.pDevice->SetTexture(ps_it, NULL));
	}
	for (u32 vs_it = 0; vs_it < 5; ++vs_it) if (!used_vs[vs_it] && textures_vs[vs_it]) {
		textures_vs[vs_it] = NULL;
		CHK_DX(HW.pDevice->SetTexture(vs_it + 256, NULL));
	}
}
#endif
