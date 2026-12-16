#pragma once

#include <algorithm>
#include <iterator>

namespace xbox_smem {
    const unsigned batch_size=64;

    template<class Vector>
    void merge_tail(Vector& entries,unsigned tail_count)
    {
        typedef typename Vector::value_type Entry;
        if (!tail_count || entries.size()==tail_count) return;

        unsigned prefix=unsigned(entries.size())-tail_count;
        if (smem_search(entries[prefix-1],entries[prefix])) return;
        Entry tail[batch_size];
        std::copy(entries.begin()+prefix,entries.end(),tail);
        unsigned dst=unsigned(entries.size());
        // Write backward so the prefix can be merged in place. New equal
        // keys precede older ones, as with insertion at lower_bound.
        while (tail_count) {
            if (prefix && !smem_search(entries[prefix-1],tail[tail_count-1]))
                entries[--dst]=entries[--prefix];
            else
                entries[--dst]=tail[--tail_count];
        }
    }

    template<class Vector>
    typename Vector::iterator tail_begin(Vector& entries)
    {
        return entries.end()-entries.size()%batch_size;
    }

    template<class Iterator>
    typename std::iterator_traits<Iterator>::value_type find_equal(
        Iterator first,Iterator last,const smem_value& key,const void* bytes)
    {
        for (;first!=last && (*first)->dwCRC==key.dwCRC && (*first)->dwLength==key.dwLength;++first)
            if (memcmp((*first)->value,bytes,key.dwLength)==0) return *first;
        return 0;
    }
}

