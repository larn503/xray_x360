#pragma once
#include "xrCDB.h"

namespace CDB
{
    // Transfer two xr_alloc arrays to a new model. On return the source pointers
    // are null and the material callback has finished, including with -mt_cdb.
    void build_owned(MODEL& model, Fvector*& vertices, int vertex_count,
        TRI*& triangles, int triangle_count, build_callback* callback, void* context);
}
