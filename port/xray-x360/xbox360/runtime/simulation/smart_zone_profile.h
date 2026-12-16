#pragma once

namespace smart_zone_profile {
enum { maxSymbols=128 };
struct Time {
    u64 total, exclusive, max;
    u32 calls;
};
struct Symbol {
    char source[80];
    int line;
    Time total, peak;
};
struct Window {
    Symbol symbols[maxSymbols];
    u64 total, worst, hookTicks;
    u32 count, calls, events, skipped, invalid, overflow;
    u32 worstObject, worstFrame;
};
}
extern "C" void xr_smart_zone_profile_begin();
extern "C" const smart_zone_profile::Window* xr_smart_zone_profile_end();
