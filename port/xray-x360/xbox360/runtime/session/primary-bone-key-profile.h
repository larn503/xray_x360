#pragma once

namespace primary_bone_key_profile {
    enum Field { Primary, Additive, DecodedPrimary, Fields };
    extern "C" bool xr_skip_primary_bone_key;
    extern "C" void xr_primary_bone_key_measure(bool active);
    extern "C" void xr_primary_bone_key_read(u64 (&out)[Fields]);
}
