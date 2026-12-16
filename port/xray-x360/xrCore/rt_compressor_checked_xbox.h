#pragma once
#ifdef _XBOX
enum xr_rtc_error {
    xr_rtc_ok=0,xr_rtc_empty=1,xr_rtc_size_overflow=2,xr_rtc_null=3,
    xr_rtc_address_overflow=4,xr_rtc_overlap=5,xr_rtc_small_output=6,
    xr_rtc_init_failed=7,xr_rtc_codec_failed=8
};
struct xr_rtc_result {
    unsigned error,written;int codec;
    xr_rtc_result(unsigned e=0,unsigned w=0,int c=0):error(e),written(w),codec(c){}
};
xr_rtc_result xr_rtc_initialize_checked_xbox();
xr_rtc_result xr_rtc_bound_checked_xbox(unsigned size);
xr_rtc_result xr_rtc_compress_checked_xbox(void* destination,unsigned capacity,const void* source,unsigned size);
xr_rtc_result xr_rtc_decompress_checked_xbox(void* destination,unsigned capacity,const void* source,unsigned size);
#endif
