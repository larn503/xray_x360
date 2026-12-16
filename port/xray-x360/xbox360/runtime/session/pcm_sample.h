// Convert finite, normal IEEE binary32 PCM to signed 16-bit. Scaling by 2^15
// changes only the binary exponent. Subnormal and nonfinite inputs go through
// the original validation and conversion in the caller.
inline bool xr_pcm_normal_sample(u32 bits,short& output)
{
    const u32 magnitude=bits & 0x7fffffffu;
    const bool negative=(bits>>31)!=0;
    if(magnitude>=0x7f800000u || (magnitude && magnitude<0x00800000u)) return false;
    if(magnitude>=0x3f800000u) { output=negative?-32768:32767; return true; }
    // Same rounding as floor, including the legacy signed-zero result.
    if(magnitude<0x38000000u) { output=negative?-1:0; return true; }
    const u32 mantissa=0x800000u | (magnitude&0x7fffffu);
    const u32 shift=135u-(magnitude>>23);
    output=negative?short(-1-int((mantissa-1)>>shift)):short(mantissa>>shift);
    return true;
}
