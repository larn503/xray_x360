#include "stdafx.h"
#include "original_queries_xbox.h"
#include "static_scene_assets_xbox.h"
#include "../xrRender/r__sector.h"
#include "../xr_cform_stream_xbox.h"
#include "static_sector_query.inl"
#include "../xr_collide_defs.h"
#include "../cl_intersect.h"
#include "../static_ray_test.inl"

#if defined(_XBOX) && defined(XR_R1_STATIC_SCENE)
namespace {
    void hash_word(u32& hash,u32 value) {
        for (unsigned i=0;i<4;++i) { hash=(hash^u8(value))*16777619u;value>>=8; }
    }
    void hash_float(u32& hash,float value) {
        u32 bits;CopyMemory(&bits,&value,4);hash_word(hash,bits);
    }
    u32 model_hash(CDB::MODEL& model) {
        u32 hash=2166136261u;
        for (int i=0;i<model.get_verts_count();++i) {
            const Fvector& v=model.get_verts()[i];
            hash_float(hash,v.x);hash_float(hash,v.y);hash_float(hash,v.z);
        }
        for (int i=0;i<model.get_tris_count();++i) {
            const CDB::TRI& t=model.get_tris()[i];
            for (unsigned j=0;j<3;++j) hash_word(hash,t.verts[j]);
            const u32 pc_payload=t.material | (t.suppress_shadows<<14) | (t.suppress_wm<<15) | (t.sector<<16);
            hash_word(hash,pc_payload);
        }
        return hash;
    }
}
xrR1OriginalQueries::xrR1OriginalQueries() : static_model(NULL),portal_model(NULL),collider(NULL),failure(NULL) {}
xrR1OriginalQueries::~xrR1OriginalQueries() {
    xr_delete(collider);xr_delete(portal_model);xr_delete(static_model);
    Msg("R1_ORIGINAL_QUERY_MODELS_RELEASED");
}
bool xrR1OriginalQueries::load(xrR1StaticAssets& assets)
{
    if (static_model || portal_model || collider) { failure="original_query_load_state";return false; }
    {
        CStreamReader* reader=FS.rs_open("$level$","level.cform");
        if (!reader) { failure="original_cform_open";return false; }
        xr_xbox_cform::geometry geometry;
        failure=xr_xbox_cform::load(*reader,geometry);FS.r_close(reader);
        if (failure) { Msg("R1_ORIGINAL_CFORM_FAILED reason=%s",failure);return false; }
        for (u32 i=0;i<geometry.tri_count;++i) if ((geometry.tris[i].dummy>>16)>=assets.Sectors.size()) {
            failure="original_cform_sector_reference";return false;
        }
        if (!xr_xbox_cform::host_payload_layout()) { failure="original_cform_payload_layout";return false; }
        source_bounds=geometry.bounds;
        xr_xbox_cform::convert_payloads_for_model(geometry);
        static_model=xr_new<CDB::MODEL>();
        static_model->build(geometry.verts,geometry.vert_count,geometry.tris,geometry.tri_count);
        static_model->syncronize();
    }
    CDB::Collector collector;
    for (unsigned i=0;i<assets.Portals.size();++i) {
        const svector<Fvector,8>& vertices=assets.Portals[i]->getPoly();
        for (unsigned j=2;j<vertices.size();++j) collector.add_face_packed_D(vertices[0],vertices[j-1],vertices[j],i);
    }
    if (collector.getVS()<4 || collector.getTS()<2) { failure="original_portal_query_model_size";return false; }
    portal_model=xr_new<CDB::MODEL>();
    portal_model->build(collector.getV(),int(collector.getVS()),collector.getT(),int(collector.getTS()));
    portal_model->syncronize();collider=xr_new<CDB::COLLIDER>();
    Msg("R1_ORIGINAL_QUERY_MODELS_READY vertices=%u triangles=%u portal_vertices=%u portal_triangles=%u cform_hash=%08x model_memory=%u",
        static_model->get_verts_count(),static_model->get_tris_count(),portal_model->get_verts_count(),portal_model->get_tris_count(),
        model_hash(*static_model),static_model->memory()+portal_model->memory());
    return true;
}
CSector* xrR1OriginalQueries::detect(const Fvector& position,xrR1StaticAssets& assets,bool trace)
{
    R_ASSERT(static_model && portal_model && collider);
    xr_r1_sector_query_trace query;
    CSector* sector=static_cast<CSector*>(xr_r1_detect_static_sector(position,*collider,portal_model,static_model,assets,&query));
    if (trace) {
        unsigned id=assets.Sectors.size();
        for (unsigned i=0;i<assets.Sectors.size();++i) if (sector==assets.Sectors[i]) { id=i;break; }
        Msg("R1_ORIGINAL_SECTOR_QUERY frame=%u sector=%u portal_id=%d static_id=%d portal_range=%f static_range=%f",
            Device.dwFrame,id,query.portal_id,query.static_id,query.portal_range,query.static_range);
    }
    return sector;
}
unsigned xrR1OriginalQueries::mark_near_portals(const Fvector& position,xrR1StaticAssets& assets)
{
    R_ASSERT(portal_model && collider);
    Fvector radius;radius.set(EPS_L*2,EPS_L*2,EPS_L*2);
    collider->box_options(CDB::OPT_FULL_TEST);collider->box_query(portal_model,position,radius);
    for (int i=0;i<collider->r_count();++i) {
        const unsigned id=portal_model->get_tris()[collider->r_begin()[i].id].dummy;
        R_ASSERT(id<assets.Portals.size());assets.Portals[id]->bDualRender=TRUE;
    }
    return collider->r_count();
}
bool xrR1OriginalQueries::occluded(const Fvector& start,const Fvector& direction,float range,collide::ray_cache* cache)
{
    R_ASSERT(static_model && collider);
    return xr_static_ray_test(*collider,*static_model,start,direction,range,cache)!=FALSE;
}
#endif
