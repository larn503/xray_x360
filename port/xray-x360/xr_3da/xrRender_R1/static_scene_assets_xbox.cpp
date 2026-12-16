#include "../stdafx.h"
#include "static_scene_assets_xbox.h"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
namespace { xrR1StaticAssets* active_assets = NULL; }

xrR1StaticAssets& xr_r1_static_assets()
{
    R_ASSERT2(active_assets, "No native R1 static asset owner bound");
    return *active_assets;
}

void xr_r1_bind_static_assets(xrR1StaticAssets* assets)
{
    R_ASSERT2(!assets || !active_assets, "Native R1 asset owner already bound");
    active_assets = assets;
}
#endif
