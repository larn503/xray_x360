#pragma once
struct evaluation_input {LPCSTR name;u32 bytes,variables,function,parameters;u64 fingerprint;};
static const evaluation_input evaluation_inputs[]={
    {"common\\weaponeffectiveness.efd",1796,3,61,432,0x1e6aefe9c5a87d5cui64},
    {"common\\creatureeffectiveness.efd",1820,2,62,441,0x392d0681292a751dui64},
    {"common\\intcreatureeffectiveness.efd",456,2,63,100,0xa460e649cc242d12ui64},
    {"common\\accweaponeffectiveness.efd",456,2,64,100,0xe6f9226d7f0260a9ui64},
    {"common\\fincreatureeffectiveness.efd",2240,4,65,540,0x2ff1dff751eb3f60ui64},
    {"common\\victoryprobability.efd",1656,2,66,400,0xc1d63aedb4fd7680ui64},
    {"common\\entitycost.efd",248,3,67,45,0xc0abb6543b279b7dui64},
    {"common\\expediency.efd",1080,4,68,250,0x95430fcb7a04dffbui64},
    {"common\\surgedeathprobability.efd",104,1,69,15,0xf89990b60db7e3d3ui64},
    {"common\\equipmentvalue.efd",248,3,70,45,0x9d54df459416732bui64},
    {"common\\mainweaponvalue.efd",1520,4,71,360,0x7ff7a38ce47dd144ui64},
    {"common\\smallweaponvalue.efd",176,2,72,30,0x611bf079c7ad0283ui64},
    {"alife\\terraintype.efd",104,1,73,15,0x24a2ca90d5ca80baui64},
    {"alife\\weaponattacktimes.efd",124,1,74,20,0xd763f0d011ab9837ui64},
    {"alife\\weaponsuccessprobability.efd",124,1,75,20,0x0eb415262720c178ui64},
    {"alife\\enemydetectability.efd",256,2,76,50,0x53fe72b107b9112dui64},
    {"alife\\enemydetectprobability.efd",256,2,77,50,0x9bb4d5187801f1acui64},
    {"alife\\enemyretreatprobability.efd",156,2,78,25,0x11cbc68ca417ce76ui64},
    {"alife\\anomalydetectprobability.efd",152,2,79,24,0xad37b1fd6de0c3a5ui64},
    {"alife\\anomalyinteractprobability.efd",236,2,80,45,0x7a1805380f4a9dd0ui64},
    {"alife\\anomalyretreatprobability.efd",568,3,81,125,0x7a213cd434f92952ui64},
    {"alife\\birthpercentage.efd",128,1,82,21,0xba2140cd6b71b478ui64},
    {"alife\\birthprobability.efd",128,1,83,21,0xacb8cd282edac636ui64},
    {"alife\\birthspeed.efd",128,1,84,21,0xf772956e5dd4a651ui64},
};
static const char* evaluation_bad_cases[]={"empty","short_header","short_variables","bad_version","bad_format","zero_variables","huge_variables","range_zero","range_huge","variable_type","function_type","result_nan","result_infinity","reversed_results","zero_patterns","huge_patterns","zero_cardinality","huge_cardinality","bad_index","parameter_nan","parameter_infinity","truncated_parameter","extra_byte","multiply_overflow","pattern_sum_overflow"};
