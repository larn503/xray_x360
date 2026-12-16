#ifndef XR_R1_STATIC_RECORDS_LE_H
#define XR_R1_STATIC_RECORDS_LE_H
#include "../xrRender/ogf_header_le.h"

struct xr_r1_portal_fields {
    unsigned short front,back;
    unsigned count;
    float vertices[6][3];
};
inline bool xr_r1_decode_portal_le(const unsigned char* bytes,unsigned size,unsigned sectors,xr_r1_portal_fields* output)
{
    if (!bytes || !output || size!=80) return false;
    xr_r1_portal_fields decoded;
    memset(&decoded,0,sizeof(decoded));
    decoded.front=xr_read_le16(bytes);decoded.back=xr_read_le16(bytes+2);decoded.count=xr_read_le32(bytes+76);
    if (decoded.front>=sectors || decoded.back>=sectors || decoded.front==decoded.back || decoded.count<3 || decoded.count>6) return false;
    // The PC svector stores six slots then Count. Unused slots are opaque
    // padding; only active vertices affect the genuine portal polygon.
    for (unsigned i=0;i<decoded.count;++i) for (unsigned k=0;k<3;++k)
        if (!xr_ogf_finite_float_le(bytes+4+12*i+4*k,decoded.vertices[i][k])) return false;
    *output=decoded;return true;
}

struct xr_r1_glow_fields { float position[3],radius;unsigned short shader; };
inline bool xr_r1_decode_glow_le(const unsigned char* bytes,unsigned size,unsigned shaders,xr_r1_glow_fields* output)
{
    if (!bytes || !output || size!=18) return false;
    xr_r1_glow_fields decoded;
    for (unsigned k=0;k<3;++k) if (!xr_ogf_finite_float_le(bytes+4*k,decoded.position[k])) return false;
    if (!xr_ogf_finite_float_le(bytes+12,decoded.radius) || decoded.radius<=0) return false;
    decoded.shader=xr_read_le16(bytes+16);
    if (!decoded.shader || decoded.shader>=shaders) return false;
    *output=decoded;return true;
}
#endif
