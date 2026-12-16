#pragma once
#include "PHRuntimeServices.h"

// The physics world owns its contact caches for the lifetime of one static model.
IC CDB::TRI* ph_saved_triangle(u32 id)
{
    CDB::MODEL* model = ph_static_model();
    R_ASSERT2(id < u32(model->get_tris_count()), "Invalid saved static contact triangle");
    return model->get_tris() + id;
}
