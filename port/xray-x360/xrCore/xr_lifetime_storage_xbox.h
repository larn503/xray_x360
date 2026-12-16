#pragma once
#ifndef _XBOX
#error Native lifetime storage release only.
#endif

// Owners have already deleted/unregistered their elements. Keep the original
// active-lifetime cache policy, release only its now-empty backing storage.
template<class T> void xr_release_storage_xbox(T& values)
{
    R_ASSERT2(values.empty(),"Native teardown retains live container elements");
    T empty;values.swap(empty);
}
