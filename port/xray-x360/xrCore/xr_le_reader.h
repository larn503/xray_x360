#ifndef XR_LE_READER_H
#define XR_LE_READER_H

// Serialized X-Ray fields in the original PC files are little-endian.
inline unsigned short xr_read_le16(const unsigned char* bytes)
{
    return static_cast<unsigned short>(bytes[0] | (bytes[1] << 8));
}

inline unsigned int xr_read_le32(const unsigned char* bytes)
{
    return static_cast<unsigned int>(bytes[0]) |
        (static_cast<unsigned int>(bytes[1]) << 8) |
        (static_cast<unsigned int>(bytes[2]) << 16) |
        (static_cast<unsigned int>(bytes[3]) << 24);
}

#endif
