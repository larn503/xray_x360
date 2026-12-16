#include "../xrRender_R1/stdafx.h"
#include "../Frustum.h"
#include "r__sector.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
CPortalTraverser PortalTraverser;
#include "r__sector_traversal_core.inl"
#include "r__sector_visibility.inl"
#endif
