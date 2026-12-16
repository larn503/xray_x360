#include "stdafx.h"
#pragma hdrstop

#ifdef _XBOX
// Baseline PowerPC implementations. Tune only after measuring real workloads.
void __stdcall xrMemCopy_xbox(LPVOID dest, const void* src, u32 count)
{
    memcpy(dest, src, count);
}

void __stdcall xrMemFill_xbox(void* dest, int value, u32 count)
{
    memset(dest, value, count);
}

void __stdcall xrMemFill32_xbox(LPVOID dest, u32 value, u32 count)
{
    u32* words = static_cast<u32*>(dest);
    for (u32 i = 0; i < count; ++i) words[i] = value;
}
#endif
