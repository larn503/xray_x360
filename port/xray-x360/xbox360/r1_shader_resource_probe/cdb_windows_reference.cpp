#include "../../xrCDB/stdafx.h"

#include <stdio.h>

// Compile the same generated model/ray checks used by the Xbox XEX against
// the Windows baseline's xrCore and xrCDB import libraries.
#include "cdb_runtime_probe.cpp"

int main()
{
    Core._initialize("cdb_reference", NULL, FALSE);
    const char* failure = xr_cdb_runtime_probe();
    if (failure)
        printf("CDB_RUNTIME_PROBE FAIL %s\n", failure);
    else
        printf("CDB_RUNTIME_PROBE PASS sync=1 threaded=32 ray=1 flags=1\n");
    Core._destroy();
    return failure ? 1 : 0;
}
