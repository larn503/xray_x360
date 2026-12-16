#include "stdafx.h"
#if defined(XR_PHYSICS_RUNTIME) && (defined(_XBOX) || defined(XR_PHYSICS_HOST_REFERENCE))
#include "GameMtlLib.h"
#include "GameMtlLib_Read.h"
#include "GameMtlLib_PhysicsInput.h"
#include "GameMtlLib_MaterialLoad.inl"
#include "PHWorld.h"
extern CPHWorld* ph_world;

void CGameMtlLibrary::UnloadPhysics()
{
    R_ASSERT(!ph_world||!ph_world->Exist());
    R_ASSERT2(material_pairs.empty()&&material_pairs_rt.empty(),"Use ordinary Unload for a full material/effect library");
    for(GameMtlIt it=materials.begin();it!=materials.end();++it)xr_delete(*it);
    materials.clear_and_free();material_pairs.clear_and_free();material_pairs_rt.clear_and_free();
    material_index=0;material_pair_index=0;material_count=0;
}
bool CGameMtlLibrary::LoadPhysics(IReader& reader,const char*& error)
{
    error=NULL;
    if(!materials.empty()||!material_pairs.empty()||!material_pairs_rt.empty()) {
        error="material_load_state";return false;
    }
    if(ph_world&&ph_world->Exist()) { error="material_live_world";return false; }
    reader.rewind();u32 expected=0;
    error=xr_physics_material_input::validate(static_cast<const u8*>(reader.pointer()),reader.length(),expected);
    if(error)return false;
    reader.find_chunk(GAMEMTLS_CHUNK_AUTOINC);
    material_index=gamemtl_read_u32(reader);material_pair_index=gamemtl_read_u32(reader);
    IReader* table=reader.open_chunk(GAMEMTLS_CHUNK_MTLS);
    R_ASSERT(table);
    u32 ident=0;
    for(IReader* child=table->open_chunk_iterator(ident);child;child=table->open_chunk_iterator(ident,child)) {
        SGameMtl* material=xr_new<SGameMtl>();material->Load(*child);
        if(GetMaterialItByID(material->GetID())!=materials.end()||
            GetMaterialIt(*material->m_Name)!=materials.end()) {
            error="material_duplicate_identity";xr_delete(material);child->close();table->close();
            UnloadPhysics();return false;
        }
        materials.push_back(material);
    }
    table->close();
    if(materials.size()!=expected||GetMaterialIt("default")==materials.end()) {
        error="material_count_or_default";UnloadPhysics();return false;
    }
    material_count=materials.size();
    return true;
}
#endif
