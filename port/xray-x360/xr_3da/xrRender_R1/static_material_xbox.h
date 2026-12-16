#ifndef XR_R1_STATIC_MATERIAL_XBOX_H
#define XR_R1_STATIC_MATERIAL_XBOX_H
#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
class IBlender;
IBlender* xr_r1_create_static_material();
#endif
#endif
