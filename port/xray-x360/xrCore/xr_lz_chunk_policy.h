#ifndef XR_LZ_CHUNK_POLICY_H
#define XR_LZ_CHUNK_POLICY_H

#ifdef _XBOX
// Provisional per-chunk output ceiling for the Xbox reader. The largest
// measured SoC archive index is 1,207,547 bytes; larger chunks need their
// own evidence before this limit is raised. This is not an asset-file limit.
static const unsigned int XRAY_XBOX_MAX_DECODED_CHUNK = 16u * 1024u * 1024u;
#endif

#endif
