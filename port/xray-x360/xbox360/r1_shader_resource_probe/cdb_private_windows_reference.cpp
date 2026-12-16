#include "../../xrCDB/stdafx.h"

#include <stdio.h>

#include "cdb_private_probe.cpp"

int main()
{
    char path[MAX_PATH];
    const DWORD length = GetEnvironmentVariableA("XRAY_PORT_LEVEL_CFORM", path, sizeof(path));
    if (!length || length >= sizeof(path)) return 2;
#ifdef XR_CDB_PRIVATE_MATERIAL_AUDIT
    char material_path[MAX_PATH];
    const DWORD material_length = GetEnvironmentVariableA("XRAY_PORT_GAMEMTL",
        material_path, sizeof(material_path));
    if (!material_length || material_length >= sizeof(material_path)) return 2;
#endif
    Core._initialize("cdb_private_reference", NULL, FALSE);
#ifdef XR_CDB_PRIVATE_SCALAR_REFERENCE
    const int saved_cpu_features = CPU::ID.feature;
    CPU::ID.feature &= ~_CPU_FEATURE_SSE;
#endif
    u32 queries = 0, hits = 0, signature = 0, topology = 0, coarse_range = 0;
    u32 sample_topology[24] = { 0 }, sample_coarse_range[24] = { 0 };
#ifdef XR_CDB_PRIVATE_RANGE_DETAIL
    u32 first_sample_range_bits[8] = { 0 };
#endif
#ifdef XR_CDB_PRIVATE_TOPOLOGY_DETAIL
    u32 fourth_sample_hit_hash[8] = { 0 }, fourth_sample_range_bits[8] = { 0 };
#endif
#ifdef XR_CDB_PRIVATE_ALL_HITS_DETAIL
    u32 all_hit_count = 0, all_hit_hashes[8] = { 0 }, all_range_bits[8] = { 0 };
    u32 ray_bits[6] = { 0 };
#endif
#ifdef XR_CDB_PRIVATE_CORDON_DETAIL
    u32 cordon_face_hashes[16] = { 0 }, cordon_range_mm[16] = { 0 };
#endif
#ifdef XR_CDB_PRIVATE_PAYLOAD_AUDIT
    u32 payload_signature = 0;
#endif
#ifdef XR_CDB_PRIVATE_MATERIAL_AUDIT
    u32 remap_signature = 0, material_count = 0;
#endif
    const char* failure = xr_cdb_private_probe(path,
#ifdef XR_CDB_PRIVATE_MATERIAL_AUDIT
        material_path,
#endif
        queries, hits, signature,
        topology, coarse_range, sample_topology, sample_coarse_range
#ifdef XR_CDB_PRIVATE_RANGE_DETAIL
        , first_sample_range_bits
#endif
#ifdef XR_CDB_PRIVATE_TOPOLOGY_DETAIL
        , fourth_sample_hit_hash, fourth_sample_range_bits
#endif
#ifdef XR_CDB_PRIVATE_ALL_HITS_DETAIL
        , all_hit_count, all_hit_hashes, all_range_bits, ray_bits
#endif
#ifdef XR_CDB_PRIVATE_CORDON_DETAIL
        , cordon_face_hashes, cordon_range_mm
#endif
#ifdef XR_CDB_PRIVATE_PAYLOAD_AUDIT
        , payload_signature
#endif
#ifdef XR_CDB_PRIVATE_MATERIAL_AUDIT
        , remap_signature, material_count
#endif
        );
    if (failure)
        printf("CDB_PRIVATE_PROBE FAIL %s rays=%u hits=%u sig=%08X topo=%08X cm=%08X",
            failure, queries, hits, signature, topology, coarse_range);
    else
        printf("CDB_PRIVATE_PROBE PASS model=1 rays=%u hits=%u sig=%08X topo=%08X cm=%08X",
            queries, hits, signature, topology, coarse_range);
    printf(" samples=");
    for (u32 i = 0; i != 24; ++i)
        printf(" %08X/%08X", sample_topology[i], sample_coarse_range[i]);
#ifdef XR_CDB_PRIVATE_RANGE_DETAIL
    printf(" detail=");
    for (u32 i = 0; i != 8; ++i)
        printf(" %08X", first_sample_range_bits[i]);
#endif
#ifdef XR_CDB_PRIVATE_TOPOLOGY_DETAIL
    printf(" face4=");
    for (u32 i = 0; i != 8; ++i)
        printf(" %08X/%08X", fourth_sample_hit_hash[i], fourth_sample_range_bits[i]);
#endif
#ifdef XR_CDB_PRIVATE_ALL_HITS_DETAIL
    printf(" all5=%u", all_hit_count);
    for (u32 i = 0; i != 8; ++i)
        printf(" %08X/%08X", all_hit_hashes[i], all_range_bits[i]);
    printf(" ray6low=");
    for (u32 i = 0; i != 6; ++i)
        printf(" %02X", ray_bits[i] & 0xffu);
#endif
#ifdef XR_CDB_PRIVATE_CORDON_DETAIL
    printf(" cordon16=");
    for (u32 i = 0; i != 16; ++i)
        printf(" %08X/%08X", cordon_face_hashes[i], cordon_range_mm[i]);
#endif
#ifdef XR_CDB_PRIVATE_PAYLOAD_AUDIT
    printf(" payload=%08X", payload_signature);
#endif
#ifdef XR_CDB_PRIVATE_MATERIAL_AUDIT
    printf(" remap=%08X materials=%u", remap_signature, material_count);
#endif
    printf("\n");
#ifdef XR_CDB_PRIVATE_SCALAR_REFERENCE
    CPU::ID.feature = saved_cpu_features;
#endif
    Core._destroy();
    return failure ? 1 : 0;
}
