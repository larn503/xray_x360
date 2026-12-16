#include "stdafx.h"
#include "static_spatial_services_xbox.h"
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
// Render.cpp normally delegates this callback to IRender_interface::glow_destroy.
// R1 inherits that interface's empty callback (Render.h); CGlow itself performs
// real spatial/shader cleanup. The standalone owner additionally audits its
// lifetime records instead of fabricating a global renderer interface.
IRender_Glow::~IRender_Glow() { xr_r1_static_glow_destroyed(this); }
#endif
