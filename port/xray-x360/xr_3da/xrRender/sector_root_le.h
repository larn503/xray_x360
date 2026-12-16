#ifndef XR_R1_SECTOR_ROOT_LE_H
#define XR_R1_SECTOR_ROOT_LE_H

#include "../../xrCore/xr_le_reader.h"
#include "chunk_view.h"

// Sector records contain a u16 portal list and one u32 root-visual index.
// Validation is shared by the full Xbox sector loader and native static owner.
template <typename reader_type>
inline bool xr_r1_sector_root_le(reader_type& reader, unsigned int portal_count,
    unsigned int visual_count, bool need_root, unsigned int* root)
{
    if (!root) return false;
    const unsigned int position = reader.tell();
    reader_type* portals = xr_r1_open_chunk_allow_empty(reader,1); // fsP_Portals
    bool valid = portals && portals->length() % 2 == 0;
    if (valid) {
        const unsigned char* bytes = static_cast<const unsigned char*>(portals->pointer());
        for (unsigned int i = 0; i < static_cast<unsigned int>(portals->length()); i += 2)
            if (xr_read_le16(bytes + i) >= portal_count) { valid = false; break; }
    }
    if (portals) portals->close();
    unsigned int index = 0xFFFFFFFFu;
    if (valid && need_root) {
        reader_type* visual = reader.open_chunk(2); // fsP_Root
        valid = visual && visual->length() == 4;
        if (valid) {
            index = xr_read_le32(static_cast<const unsigned char*>(visual->pointer()));
            valid = index < visual_count;
        }
        if (visual) visual->close();
    }
    reader.seek(position);
    if (valid) *root = index;
    return valid;
}

#endif
