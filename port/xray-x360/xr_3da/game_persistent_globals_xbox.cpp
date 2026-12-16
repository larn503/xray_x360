#include "stdafx.h"
#pragma hdrstop
#ifdef _XBOX
#include "IGame_Persistent.h"

// Same engine-owned storage as the Windows definition in IGame_Persistent.cpp.
ENGINE_API IGame_Persistent* g_pGamePersistent = NULL;
#endif
