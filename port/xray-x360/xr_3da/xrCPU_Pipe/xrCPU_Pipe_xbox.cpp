#include "stdafx.h"
#include "xrCPU_Pipe_xbox.h"

#ifdef _XBOX
extern xrSkin1W xrSkin1W_x86;
extern xrSkin2W xrSkin2W_x86;
extern xrTransfer xrTransfer_x86;

namespace {
    void __stdcall matrix_multiply(Fmatrix* destination, Fmatrix* first, Fmatrix* second)
    {
        Fmatrix result;
        result.mul(*first, *second);
        destination->set(result);
    }
    void __stdcall memory_copy(void* destination, const void* source, u32 count)
    {
        if (count) Memory.mem_copy(destination, source, count);
    }
    void __stdcall memory_fill32(void* destination, u32 count, u32 value)
    {
        if (count) Memory.mem_fill32(destination, value, count);
    }
}

extern "C" void __cdecl xrBind_PSGP(xrDispatchTable* table, u32 features)
{
    // Xenon has no x86 SSE/3DNow dispatch mode. Use the genuine scalar paths.
    (void)features;
    R_ASSERT(table);
    table->skin1W = xrSkin1W_x86;
    table->skin2W = xrSkin2W_x86;
    table->m44_mul = matrix_multiply;
    table->transfer = xrTransfer_x86;
    table->memCopy = memory_copy;
    table->memFill = NULL; // Same unsupported optional slot as the original binder.
    table->memFill32 = memory_fill32;
}
#endif
