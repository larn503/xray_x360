#include "stdafx.h"
#ifdef _XBOX
#include "xrRender_R1/r1_rt_native_xbox.h"
#include "igame_level.h"
#endif
#pragma hdrstop

#include "ResourceManager.h"
#ifndef _EDITOR
    #include	"Render.h"
#endif

#ifndef XR_R1_STATIC_SCENE
// Native static scenes recreate their explicit owner; the PC/full-renderer
// reset API is not provided by this target. Calls to it must fail to link.
void	CResourceManager::reset_begin			()
{
#ifdef _XBOX
    xr_r1_rt_shutdown_xbox();
#endif
	// destroy everything, renderer may use
	::Render->reset_begin		();
#ifdef _XBOX
    ClearLegacyPrograms_xbox();
    if (!g_pGameLevel && strstr(Core.Params, "-session_preview_cycle")) {
        // The persistent UI keeps atlas texture handles between levels. The
        // ordinary first-bind path can restore a DDS surface on the next view.
        u32 maps = 0, bytes = 0;
        for (map_TextureIt it = m_textures.begin(); it != m_textures.end(); ++it) {
            CTexture* texture = it->second;
            if (_strnicmp(it->first, "map\\map_", 8) && _strnicmp(it->first, "map/map_", 8))
                continue;
            if (!texture->pSurface || texture->flags.bUser || texture->pTheora ||
                texture->pAVI || !texture->seqDATA.empty())
                continue;
            bytes += texture->flags.MemoryUsage;
            texture->Unload();
            ++maps;
        }
        Msg("R1_MAP_ATLAS_RELEASE maps=%u payload=%u", maps, bytes);
    }
#endif

	// destroy state-blocks
	for (u32 _it=0; _it<v_states.size(); _it++)
		_RELEASE(v_states[_it]->state);

	// destroy RTs
	for (map_RTIt rt_it=m_rtargets.begin(); rt_it!=m_rtargets.end(); rt_it++)
		rt_it->second->reset_begin();
	for (map_RTCIt rtc_it=m_rtargets_c.begin(); rtc_it!=m_rtargets_c.end(); rtc_it++)
		rtc_it->second->reset_begin();

	// destroy DStreams
	RCache.old_QuadIB			= RCache.QuadIB;
	_RELEASE					(RCache.QuadIB);
	RCache.Index.reset_begin	();
	RCache.Vertex.reset_begin	();
}

bool	cmp_rt	(const CRT* A,const CRT* B)		{ return A->_order < B->_order; }
bool	cmp_rtc	(const CRTC* A,const CRTC* B)	{ return A->_order < B->_order; }

void	CResourceManager::reset_end				()
{
	// create RDStreams
	RCache.Vertex.reset_end		();
	RCache.Index.reset_end		();
	Evict(); RCache.CreateQuadIB();

	// remark geom's which point to dynamic VB/IB
	{
		for (u32 _it=0; _it<v_geoms.size(); _it++)
		{
			SGeometry*	_G = v_geoms[_it];
			if			(_G->vb == RCache.Vertex.old_pVB)	_G->vb = RCache.Vertex.Buffer	();
			if			(_G->ib == RCache.Index.old_pIB)	_G->ib = RCache.Index.Buffer	();
			if			(_G->ib == RCache.old_QuadIB)		_G->ib = RCache.QuadIB;
		}
	}

	// create RTs in the same order as them was first created
	{
		// RT
#pragma todo("container is created in stack!")
		xr_vector<CRT*>		rt;
		for (map_RTIt rt_it=m_rtargets.begin(); rt_it!=m_rtargets.end(); rt_it++)	rt.push_back(rt_it->second);
		std::sort(rt.begin(),rt.end(),cmp_rt);
		for (u32 _it=0; _it<rt.size(); _it++)	rt[_it]->reset_end	();
	}
	{
		// RTc
#pragma todo("container is created in stack!")
		xr_vector<CRTC*>	rt;
		for (map_RTCIt rt_it=m_rtargets_c.begin(); rt_it!=m_rtargets_c.end(); rt_it++)	rt.push_back(rt_it->second);
		std::sort(rt.begin(),rt.end(),cmp_rtc);
		for (u32 _it=0; _it<rt.size(); _it++)	rt[_it]->reset_end	();
	}

	// create state-blocks
#ifndef _XBOX
	{
		for (u32 _it=0; _it<v_states.size(); _it++)
			v_states[_it]->state = v_states[_it]->state_code.record();
	}
#endif

	// create everything, renderer may use
	::Render->reset_end		();
}

#endif

template<class C>	void mdump(C c)
{
	if (0==c.size())	return;
	for (C::iterator I=c.begin(); I!=c.end(); I++)
		Msg	("*        : %3d: %s",I->second->dwReference, I->second->cName.c_str());
}

CResourceManager::~CResourceManager		()
{
	DestroyNecessaryTextures	();
#ifdef _XBOX
    ClearLegacyPrograms_xbox();
#endif
	Dump						(false);
}

void CResourceManager::Dump(bool bBrief)
{
	Msg		("* RM_Dump: textures  : %d",		m_textures.size());		if(!bBrief) mdump(m_textures);
	Msg		("* RM_Dump: rtargets  : %d",		m_rtargets.size());		if(!bBrief) mdump(m_rtargets);
	Msg		("* RM_Dump: rtargetsc : %d",		m_rtargets_c.size());	if(!bBrief) mdump(m_rtargets_c);
	Msg		("* RM_Dump: vs        : %d",		m_vs.size());			if(!bBrief) mdump(m_vs);
	Msg		("* RM_Dump: ps        : %d",		m_ps.size());			if(!bBrief) mdump(m_ps);
	Msg		("* RM_Dump: dcl       : %d",		v_declarations.size());
	Msg		("* RM_Dump: states    : %d",		v_states.size());
	Msg		("* RM_Dump: tex_list  : %d",		lst_textures.size());
	Msg		("* RM_Dump: matrices  : %d",		lst_matrices.size());
	Msg		("* RM_Dump: lst_constants: %d",	lst_constants.size());
	Msg		("* RM_Dump: v_passes  : %d",		v_passes.size());
	Msg		("* RM_Dump: v_elements: %d",		v_elements.size());
	Msg		("* RM_Dump: v_shaders : %d",		v_shaders.size());
}
