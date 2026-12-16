#ifndef XR_LUABIND_STATIC_XBOX_H
#define XR_LUABIND_STATIC_XBOX_H
#ifdef _XBOX
// Use original read-only configuration/ABI, then select static API linkage.
// Both producer and consumer must include this before other luabind headers.
#include <luabind/config.hpp>
#undef LUABIND_API
#define LUABIND_API
#endif
#endif
