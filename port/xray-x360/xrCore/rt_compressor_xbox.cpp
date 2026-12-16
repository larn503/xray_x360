#include "stdafx.h"
#include "rt_compressor.h"
#include "rt_compressor_checked_xbox.h"
#include "rt_lzo1x.h"
#include "rt_lzo1x_bounds_xbox.h"
#ifndef _XBOX
#error Native RTC source requires the Xbox build
#endif

namespace {
volatile LONG rtc_init_state=0;int rtc_init_code=LZO_E_ERROR;
__declspec(thread) lzo_align_t rtc_workspace[(LZO1X_1_MEM_COMPRESS+sizeof(lzo_align_t)-1)/sizeof(lzo_align_t)];
unsigned spans(void* destination,unsigned capacity,const void* source,unsigned size)
{
    if(!destination||!source)return xr_rtc_null;
    const size_t d=reinterpret_cast<size_t>(destination),s=reinterpret_cast<size_t>(source);
    if(capacity>size_t(-1)-d||size>size_t(-1)-s)return xr_rtc_address_overflow;
    if(capacity&&size&&d<s+size&&s<d+capacity)return xr_rtc_overlap;
    return xr_rtc_ok;
}
void stop(const char* operation,const xr_rtc_result& r)
{
    Msg("RTC_INVALID operation=%s error=%u codec=%d",operation,r.error,r.codec);
    FATAL("RTC_INVALID");
}
}

xr_rtc_result xr_rtc_initialize_checked_xbox()
{
    for(;;){
        const LONG state=InterlockedCompareExchange(&rtc_init_state,1,0);
        if(state==2)return xr_rtc_result();
        if(state==3)return xr_rtc_result(xr_rtc_init_failed,0,rtc_init_code);
        if(state==0){
            rtc_init_code=lzo_init();
            InterlockedExchange(&rtc_init_state,rtc_init_code==LZO_E_OK?2:3);
            return rtc_init_code==LZO_E_OK?xr_rtc_result():xr_rtc_result(xr_rtc_init_failed,0,rtc_init_code);
        }
        Sleep(0);
    }
}
xr_rtc_result xr_rtc_bound_checked_xbox(unsigned size)
{
    if(!size)return xr_rtc_result(xr_rtc_empty);
    const unsigned extra=size/16+67;
    if(size>0xFFFFFFFFu-extra)return xr_rtc_result(xr_rtc_size_overflow);
    return xr_rtc_result(xr_rtc_ok,size+extra);
}
xr_rtc_result xr_rtc_compress_checked_xbox(void* destination,unsigned capacity,const void* source,unsigned size)
{
    const xr_rtc_result bound=xr_rtc_bound_checked_xbox(size);if(bound.error)return bound;
    const unsigned error=spans(destination,capacity,source,size);if(error)return xr_rtc_result(error);
    if(capacity<bound.written)return xr_rtc_result(xr_rtc_small_output);
    const xr_rtc_result init=xr_rtc_initialize_checked_xbox();if(init.error)return init;
    lzo_uint written=capacity;
    const int code=lzo1x_1_compress(static_cast<const lzo_byte*>(source),size,
        static_cast<lzo_byte*>(destination),&written,rtc_workspace);
    if(code!=LZO_E_OK||written>capacity)return xr_rtc_result(xr_rtc_codec_failed,0,code);
    return xr_rtc_result(xr_rtc_ok,written,code);
}
xr_rtc_result xr_rtc_decompress_checked_xbox(void* destination,unsigned capacity,const void* source,unsigned size)
{
    if(!size)return xr_rtc_result(xr_rtc_empty);
    const unsigned error=spans(destination,capacity,source,size);if(error)return xr_rtc_result(error);
    unsigned expected=0;
    const int validation=xr_lzo1x_preflight(static_cast<const unsigned char*>(source),size,capacity,&expected);
    if(validation!=LZO_E_OK)return xr_rtc_result(xr_rtc_codec_failed,0,validation);
    const xr_rtc_result init=xr_rtc_initialize_checked_xbox();if(init.error)return init;
    lzo_uint written=capacity;
    const int code=lzo1x_decompress_safe(static_cast<const lzo_byte*>(source),size,
        static_cast<lzo_byte*>(destination),&written,NULL);
    if(code!=LZO_E_OK||written>capacity||written!=expected)return xr_rtc_result(xr_rtc_codec_failed,0,code);
    return xr_rtc_result(xr_rtc_ok,written,code);
}
void rtc_initialize(){const xr_rtc_result r=xr_rtc_initialize_checked_xbox();if(r.error)stop("initialize",r);}
u32 rtc_csize(u32 size){const xr_rtc_result r=xr_rtc_bound_checked_xbox(size);if(r.error){stop("size",r);return 0;}return r.written;}
u32 rtc_compress(void* dst,u32 cap,const void* src,u32 size){const xr_rtc_result r=xr_rtc_compress_checked_xbox(dst,cap,src,size);if(r.error){stop("compress",r);return 0;}return r.written;}
u32 rtc_decompress(void* dst,u32 cap,const void* src,u32 size){const xr_rtc_result r=xr_rtc_decompress_checked_xbox(dst,cap,src,size);if(r.error){stop("decompress",r);return 0;}return r.written;}
