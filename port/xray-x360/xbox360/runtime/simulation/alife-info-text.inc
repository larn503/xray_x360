namespace {
    bool info_text_enabled;
    bool info_text_verify;
    volatile LONG info_text_matches, info_text_misses, info_text_fallback;

    bool contains_info_text(const KNOWN_INFO_VECTOR& known, LPCSTR name)
    {
        const u32 length = xr_strlen(name);
        for (KNOWN_INFO_VECTOR::const_iterator item=known.begin(); item!=known.end(); ++item) {
            const shared_str& id = item->info_id;
            if (*id && id.size()==length && !memcmp(*id,name,length))
                return true;
        }
        return false;
    }
}

extern "C" void xr_alife_info_text_options(bool enabled, bool verify)
{
    info_text_enabled = enabled;
    info_text_verify = enabled && verify;
}

extern "C" void xr_alife_info_text_stats(u32 (&out)[3])
{
    out[0]=u32(InterlockedCompareExchange(&info_text_matches,0,0));
    out[1]=u32(InterlockedCompareExchange(&info_text_misses,0,0));
    out[2]=u32(InterlockedCompareExchange(&info_text_fallback,0,0));
}
