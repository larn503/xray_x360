static void print_ogg_metadata(const xr_ogg_sample& sample,unsigned group,unsigned index,u32 frame)
{
    record("CORDON_OGG_METADATA group=%u index=%u frame=%u inspection=%I64u eligible=%I64u bypassed=%I64u checked=%I64u different=%I64u fallback=%I64u header=%I64u initial=%I64u tail=%I64u links=%I64u position=%I64u setup=%I64u setup_hits=%I64u setup_misses=%I64u setup_reopens=%I64u\n",
        group,index,frame,sample.inspection_calls,sample.eligible,sample.bypassed,sample.checked,sample.different,
        sample.fallback,sample.ticks[xr_ogg_header],sample.ticks[xr_ogg_initial],sample.ticks[xr_ogg_tail],
        sample.ticks[xr_ogg_links],sample.ticks[xr_ogg_position],sample.ticks[xr_ogg_setup],
        sample.setup_hits,sample.setup_misses,sample.setup_reopens);
}
