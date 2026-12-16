#include "stdafx.h"
#if defined(_XBOX) && !defined(MASTER_GOLD)
// Same real option state and initializer as the original CustomMonster unit.
// Script/console diagnostics do not require linking NPC implementations.
Flags32 psAI_Flags = {0};
#endif
