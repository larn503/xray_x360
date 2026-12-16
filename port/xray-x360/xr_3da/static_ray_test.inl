#ifndef XR_STATIC_RAY_TEST_INL
#define XR_STATIC_RAY_TEST_INL
// Original CObjectSpace static RayTest/cache path. Dynamic object queries stay
// in CObjectSpace; the original-scene mode contains no dynamic colliders.
template<class Collider>
BOOL xr_static_ray_test(Collider& xrc,CDB::MODEL& Static,const Fvector& start,
    const Fvector& dir,float range,collide::ray_cache* cache)
{
    xrc.ray_options(CDB::OPT_ONLYFIRST);
		// If we get here - test static model
		if (cache) 
		{
			// 0. similar query???
			if (cache->similar(start,dir,range))	{
				return cache->result;
			}

			// 1. Check cached polygon
			float _u,_v,_range;
			if (CDB::TestRayTri(start,dir,cache->verts,_u,_v,_range,false)) 
			{
				if (_range>0 && _range<range) return TRUE;
			}
			
			// 2. Polygon doesn't pick - real database query
			xrc.ray_query	(&Static,start,dir,range);
			if (0==xrc.r_count()) {
				cache->set		(start,dir,range,FALSE);
				return FALSE;
			} else {
				// cache polygon
				cache->set		(start,dir,range,TRUE);
				CDB::RESULT*	R	= xrc.r_begin();
				CDB::TRI&		T	= Static.get_tris() [ R->id ];
				Fvector*		V	= Static.get_verts();
				cache->verts[0].set	(V[T.verts[0]]);
				cache->verts[1].set	(V[T.verts[1]]);
				cache->verts[2].set	(V[T.verts[2]]);
				return TRUE;
			}
		} else {
			xrc.ray_query		(&Static,start,dir,range);
			return xrc.r_count	();
		}
}
#endif
