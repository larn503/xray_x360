#ifndef XR_R1_STATIC_SECTOR_QUERY_INL
#define XR_R1_STATIC_SECTOR_QUERY_INL
// Original R1 downward-ray sector selection, shared with explicit static assets.
struct xr_r1_sector_query_trace {
    int portal_id,static_id;
    float portal_range,static_range;
};
template<class SectorOwner,class Collider>
IRender_Sector* xr_r1_detect_static_sector(const Fvector& P,Collider& collider,
    CDB::MODEL* portal_model,CDB::MODEL* static_model,SectorOwner& owner,
    xr_r1_sector_query_trace* trace=NULL)
{

	collider.ray_options	(CDB::OPT_ONLYNEAREST);
	Fvector dir; dir.set(0,-1,0);

	// Portals model
	int		id1		= -1;
	float	range1	= 500.f;
	if (portal_model)	
	{
		collider.ray_query	(portal_model,P,dir,range1);
		if (collider.r_count()) {
			CDB::RESULT *RP1 = collider.r_begin();
			id1 = RP1->id; range1 = RP1->range; 
		}
	}

	// Geometry model
	int		id2		= -1;
	float	range2	= range1;
	collider.ray_query	(static_model,P,dir,range2);
	if (collider.r_count()) {
		CDB::RESULT *RP2 = collider.r_begin();
		id2 = RP2->id; range2 = RP2->range;
	}

	if (trace) { trace->portal_id=id1;trace->static_id=id2;trace->portal_range=range1;trace->static_range=range2; }

	// Select ID
	int ID;
	if (id1>=0) {
		if (id2>=0) ID = (range1<=range2+EPS)?id1:id2;	// both was found
		else ID = id1;									// only id1 found
	} else if (id2>=0) ID = id2;						// only id2 found
	else return 0;

	if (ID==id1) {
		// Take sector, facing to our point from portal
		CDB::TRI*	pTri	= portal_model->get_tris() + ID;
		CPortal*	pPortal	= (CPortal*)owner.Portals	[pTri->dummy];
		return pPortal->getSectorFacing(P);
	} else {
		// Take triangle at ID and use it's Sector
		CDB::TRI*	pTri	= static_model->get_tris()+ID;
		return owner.getSector(pTri->sector);
	}
}
#endif
