// xrXRC.h: interface for the xrXRC class.
//
//////////////////////////////////////////////////////////////////////

#if !defined(AFX_XRXRC_H__9AA25268_621F_4FCA_BD75_AF2E9822B8E3__INCLUDED_)
#define AFX_XRXRC_H__9AA25268_621F_4FCA_BD75_AF2E9822B8E3__INCLUDED_
#pragma once

#include "../xrCDB/xrCDB.h"

class ENGINE_API xrXRC  
{
	CDB::COLLIDER	CL;
#if defined(DEBUG) && defined(XR_PHYSICS_HOST_REFERENCE)
	CStatTimer reference_ray_time,reference_box_time,reference_frustum_time;
#endif
public:
	IC void			ray_options		(u32 f)		
	{ 
		CL.ray_options(f); 
	}
	IC void			ray_query		(const CDB::MODEL *m_def, const Fvector& r_start,  const Fvector& r_dir, float r_range = 10000.f)
	{
#ifdef DEBUG
#ifdef XR_PHYSICS_HOST_REFERENCE
		reference_ray_time.Begin();
#else
		Device.Statistic->clRAY.Begin();
#endif
#endif
		CL.ray_query(m_def,r_start,r_dir,r_range);
#ifdef DEBUG
#ifdef XR_PHYSICS_HOST_REFERENCE
		reference_ray_time.End	();
#else
		Device.Statistic->clRAY.End	();
#endif
#endif
	}
	
	IC void			box_options		(u32 f)	
	{	
		CL.box_options(f);
	}
	IC void			box_query		(const CDB::MODEL *m_def, const Fvector& b_center, const Fvector& b_dim)
	{
#ifdef DEBUG
#ifdef XR_PHYSICS_HOST_REFERENCE
		reference_box_time.Begin();
#else
		Device.Statistic->clBOX.Begin();
#endif
#endif
		CL.box_query(m_def,b_center,b_dim);
#ifdef DEBUG
#ifdef XR_PHYSICS_HOST_REFERENCE
		reference_box_time.End	();
#else
		Device.Statistic->clBOX.End	();
#endif
#endif
	}
	
	IC void			frustum_options	(u32 f)
	{
		CL.frustum_options(f);
	}
	IC void			frustum_query	(const CDB::MODEL *m_def, const CFrustum& F)
	{
#ifdef DEBUG
#ifdef XR_PHYSICS_HOST_REFERENCE
		reference_frustum_time.Begin();
#else
		Device.Statistic->clFRUSTUM.Begin();
#endif
#endif
		CL.frustum_query(m_def,F);
#ifdef DEBUG
#ifdef XR_PHYSICS_HOST_REFERENCE
		reference_frustum_time.End	();
#else
		Device.Statistic->clFRUSTUM.End	();
#endif
#endif
	}
	
	IC CDB::RESULT*	r_begin			()	{	return CL.r_begin();		};
	IC CDB::RESULT*	r_end			()	{	return CL.r_end();			};
	IC void			r_free			()	{	CL.r_free();				}
	IC int			r_count			()	{	return CL.r_count();		};
	IC void			r_clear			()	{	CL.r_clear();				};
	IC void			r_clear_compact	()	{	CL.r_clear_compact();		};
	
	xrXRC();
	~xrXRC();
};
ENGINE_API extern xrXRC XRC;

#endif // !defined(AFX_XRXRC_H__9AA25268_621F_4FCA_BD75_AF2E9822B8E3__INCLUDED_)
