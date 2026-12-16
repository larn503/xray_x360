// Shared genuine CPortal::Setup / CSector::load bodies for PC and native static ownership.
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
#define XR_SECTOR_ASSETS xr_r1_static_assets()
#define XR_SECTOR_DEDICATED false
#else
#define XR_SECTOR_ASSETS RImplementation
#define XR_SECTOR_DEDICATED g_dedicated_server
#endif

void	CPortal::Setup	(Fvector* V, int vcnt, CSector* face, CSector* back)
{
	// calc sphere
	Fbox				BB;
	BB.invalidate		();
	for (int v=0; v<vcnt; v++)
		BB.modify		(V[v]);
	BB.getsphere		(S.P,S.R);

	// 
	poly.assign			(V,vcnt);
	pFace				= face; 
	pBack				= back;
	marker				= 0xffffffff; 

	Fvector				N,T;
	N.set				(0,0,0);

	FPU::m64r();
	u32	_cnt			= 0;
	for (int i=2; i<vcnt; i++) {
		T.mknormal_non_normalized		(poly[0],poly[i-1],poly[i]);
		float		m	= T.magnitude	();
		if (m>EPS_S)	{
			N.add		(T.div(m))	;
			_cnt		++			;
		}
	}
	R_ASSERT2	(_cnt, "Invalid portal detected");
	N.div		(float(_cnt));
	P.build		(poly[0],N);
	FPU::m24r	();

	/*
	if (_abs(1-P.n.magnitude())<EPS)
	Debug.fatal		(DEBUG_INFO,"Degenerated portal found at {%3.2f,%3.2f,%3.2f}.",VPUSH(poly[0]));
	*/
}

//
CSector::~CSector()
{
}

void CSector::load		(IReader& fs)
{
#ifdef _XBOX
	u32 root = 0;
	if (!xr_r1_sector_root_le(fs, XR_SECTOR_ASSETS.Portals.size(),
		XR_SECTOR_ASSETS.Visuals.size(), !XR_SECTOR_DEDICATED, &root)) {
		FATAL("Invalid sector portal/root references"); return;
	}
#endif
	// Assign portal polygons
	u32 size			= fs.find_chunk(fsP_Portals); R_ASSERT(0==(size&1));
	u32 count			= size/2;
	m_portals.reserve	(count);
	while (count) {
#ifdef _XBOX
		u8 bytes[2]; fs.r(bytes, sizeof(bytes));
		u16 ID = xr_read_le16(bytes);
#else
		u16 ID		= fs.r_u16();
#endif
		CPortal* P	= (CPortal*)XR_SECTOR_ASSETS.getPortal	(ID);
		m_portals.push_back(P);
		count--;
	}

	if	(XR_SECTOR_DEDICATED)	m_root	= 0;
	else {
		// Assign visual
		size	= fs.find_chunk(fsP_Root);	R_ASSERT(size==4);
#ifdef _XBOX
		m_root = XR_SECTOR_ASSETS.getVisual(root);
#else
		m_root	= XR_SECTOR_ASSETS.getVisual	(fs.r_u32());
#endif
	}
}

#undef XR_SECTOR_ASSETS
#undef XR_SECTOR_DEDICATED
