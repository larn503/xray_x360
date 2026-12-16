#include "../xrRender_R1/stdafx.h"
#include "r__sector.h"
#include "../xrLevel.h"
#include "sector_root_le.h"
#include "../xrRender_R1/static_scene_assets_xbox.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
// The standalone static owner does not register the game's optional portal
// wireframe debug overlay. Polygon setup and sector loading are shared below.
CPortal::CPortal() { marker=0xFFFFFFFFu;bDualRender=FALSE; }
CPortal::~CPortal() {}
#include "r__sector_loader.inl"
#endif
