static void print_voice_variants(const voice_variants::Counters& counts,unsigned group,unsigned index,u32 frame)
{
    record("CORDON_VOICE_VARIANTS group=%u index=%u frame=%u linear_probes=%I64u linear_hits=%I64u linear_ticks=%I64u range_queries=%I64u range_ticks=%I64u range_hits=%I64u fallback=%I64u checked=%I64u different=%I64u collection_queries=%I64u collection_hits=%I64u collection_search_ticks=%I64u\n",
        group,index,frame,counts.linear_probes,counts.linear_hits,counts.linear_ticks,
        counts.range_queries,counts.range_ticks,counts.range_hits,counts.fallback,counts.checked,counts.different,
        counts.collection_queries,counts.collection_hits,counts.collection_search_ticks);
}
