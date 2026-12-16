#pragma once

namespace xr_sector_point {
    // Test the IEEE binary32 representation. Floating comparisons can assume
    // finite values under the native XDK floating-point optimization settings.
    inline bool finite(const unsigned point[3])
    {
        const unsigned exponent = 0x7f800000u;
        return (point[0] & exponent) != exponent &&
               (point[1] & exponent) != exponent &&
               (point[2] & exponent) != exponent;
    }
}
