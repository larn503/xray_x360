#include "stdafx.h"
#if defined(XR_PHYSICS_RUNTIME) && (defined(_XBOX) || defined(XR_PHYSICS_HOST_REFERENCE))
#include "ClimableObject.h"
#include "PHCharacter.h"
#include "MathUtils.h"
static const float down_leader_extension_tolerance=0.2f;
static const float up_leader_extension_tolerance=0.0f;
#include "ClimableObject_Geometry.inl"
#endif
