// stdafx.h : include file for standard system include files,
// or project specific include files that are used frequently, but
// are changed infrequently
//
#ifndef stdafxH
#define stdafxH
#pragma once
#ifdef XRAY_P1_LZHUF_PROBE
#include "../xbox360/p1_core/lzhuf_probe_shim.h"
#else
#include "xrCore.h"
#include "xrCore_platform.h"
#endif

#endif

#pragma hdrstop

