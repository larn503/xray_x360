#pragma once

#include "..\\stdafx.h"

#ifdef _XBOX
// Native scalar CPU routines do not use x86 intrinsics.
#else
#pragma warning(disable:4995)
#include <xmmintrin.h>
#pragma warning(default:4995)
#endif
