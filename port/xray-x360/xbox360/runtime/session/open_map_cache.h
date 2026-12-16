#pragma once
namespace open_map_cache {
// File chunk sizes include declarations and counts, so they conservatively
// bound the payload. Leave headroom for the remaining level-loading stages.
inline bool fits(unsigned vb,unsigned ib,unsigned baseline,unsigned available) {
    const unsigned ceiling=baseline+8u*1024*1024;
    const unsigned reserve=128u*1024*1024;
    return vb && ib && vb<=ceiling && ib<=ceiling-vb &&
        available>=reserve && vb+ib<=available-reserve;
}
}
