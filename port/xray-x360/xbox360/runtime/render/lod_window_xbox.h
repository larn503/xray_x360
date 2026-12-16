#pragma once

// offset and length are indices, relative to the full mesh, validated at load.
inline void level_lod_index_span(unsigned total, unsigned offset, unsigned length,
                                 unsigned& first, unsigned& count)
{
    first=0;
    count=total;
    if (!length || offset>total || length>total-offset) return;
    const unsigned page=4096;
    first=offset-(offset%page);
    const unsigned end=offset+length;
    const unsigned pad=(page-end%page)%page;
    count=end-first+(pad>total-end ? total-end : pad);
}
