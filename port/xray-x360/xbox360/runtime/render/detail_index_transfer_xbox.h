#pragma once

// Detail batches can start at an odd index in the dynamic buffer.
inline void transfer_detail_indices(const u16* source, u16* destination, u32 count, u32 offset)
{
    for (u32 index = 0; index < count; ++index)
        destination[index] = u16(source[index] + offset);
}
