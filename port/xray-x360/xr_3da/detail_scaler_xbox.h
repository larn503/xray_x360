#pragma once
#ifndef _XBOX
#error Native detail-scaler ownership only.
#endif
#include "r_constants.h"
extern float r__dtex_range;

// Both native metadata producers use this concrete owner. R_constant_setup
// intentionally keeps its original public ABI and nonvirtual destructor.
class xr_detail_scaler_xbox: public R_constant_setup {
    float scale;
public:
    explicit xr_detail_scaler_xbox(float value):scale(value){}
    virtual void setup(R_constant* constant)
    {
        RCache.set_c(constant,scale,scale,scale,1/r__dtex_range);
    }
    static void destroy(R_constant_setup*& value)
    {
        if(!value)return;
        xr_detail_scaler_xbox* owner=dynamic_cast<xr_detail_scaler_xbox*>(value);
        R_ASSERT2(owner,"Unexpected native detail-scaler owner");
        xr_delete(owner);value=NULL;
    }
};
