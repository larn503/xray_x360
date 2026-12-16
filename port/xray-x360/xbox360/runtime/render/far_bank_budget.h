#pragma once

namespace far_index_budget {
    const unsigned bankBytes = 2u << 20;
    const unsigned alignment = 1u << 16;
    const unsigned pinnedLimit = 1536u << 10;
    const unsigned lastBank = 2;

    inline unsigned pinned_size(unsigned bytes)
    {
        if (!bytes || bytes > pinnedLimit) return 0;
        return (bytes + alignment - 1) & ~(alignment - 1);
    }

    inline unsigned capacity_bytes(unsigned slot, unsigned pinned)
    {
        return bankBytes - (slot == lastBank ? pinned : 0);
    }
}
