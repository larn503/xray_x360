#include "stdafx.h"
#ifdef _XBOX
// Shared console command storage; the Win32 window owns its Windows definition.
typedef char xr_console_rate_int32[(sizeof(int)==4)?1:-1];
int g_svTextConsoleUpdateRate = 1;
#endif
