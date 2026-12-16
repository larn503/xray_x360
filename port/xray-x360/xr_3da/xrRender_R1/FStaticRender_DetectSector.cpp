#include "stdafx.h"
#include "static_sector_query.inl"

#ifdef _XBOX
#include "../../xbox360/runtime/spatial/sector_trace.inc"
#include "../../xbox360/runtime/spatial/sector_finite.h"
namespace {
    const unsigned sector_cache_size = 4096;
    struct SectorEntry {
        u32 point[3];
        IRender_Sector* sector;
        bool cached;
    };
    SectorEntry sector_cache[sector_cache_size];
    const CDB::MODEL* cached_static_model;
    const CDB::MODEL* cached_portal_model;
    u64 cache_hits, cache_queries, cache_audits, cache_mismatches;
    bool enabled = true;
    bool audit_enabled = false;
}

void xr_clear_r1_sector_cache_xbox() {
    ZeroMemory(sector_cache,sizeof(sector_cache));
    cached_static_model = cached_portal_model = NULL;
}

extern "C" void xr_cordon_sector_totals(u64* out) {
    out[0]=cache_queries;
    out[1]=cache_hits;
    out[2]=cache_audits;
    out[3]=cache_mismatches;
}
extern "C" void xr_cordon_sector_enable(bool value) { enabled = value; }
extern "C" void xr_cordon_sector_audit(bool value) { audit_enabled = value; }
#endif
IRender_Sector* CRender::detectSector(const Fvector& P)
{
#ifdef _XBOX
    SectorTrace trace(P);
    u32 point[3];
    CopyMemory(point,&P,sizeof(point));
    if (!xr_sector_point::finite(point)) {
        // No valid ray can be formed. ISpatial retains its last known sector.
        trace.invalid_point=true;
        return NULL;
    }
    CDB::MODEL* static_model = g_pGameLevel->ObjectSpace.GetStaticModel();
    MeasuredSectorCollider measured(Sectors_xrc,rmPortals,trace);
    if (!enabled) {
        if (trace.start) return xr_r1_detect_static_sector(P,measured,rmPortals,static_model,*this);
        return xr_r1_detect_static_sector(P,Sectors_xrc,rmPortals,static_model,*this);
    }
    if (cached_static_model != static_model || cached_portal_model != rmPortals) {
        xr_clear_r1_sector_cache_xbox();
        cached_static_model = static_model;
        cached_portal_model = rmPortals;
    }
    const u32 hash = point[0]*73856093u ^ point[1]*19349663u ^ point[2]*83492791u;
    SectorEntry& entry = sector_cache[(hash^(hash>>16))&(sector_cache_size-1)];
    ++cache_queries;
    if (entry.cached && entry.point[0]==point[0] && entry.point[1]==point[1] && entry.point[2]==point[2]) {
        ++cache_hits;
        trace.cache_hit=true;
        if (!audit_enabled || (cache_hits & 127)) return entry.sector;
        ++cache_audits;
        IRender_Sector* actual = trace.start ? xr_r1_detect_static_sector(P,measured,rmPortals,static_model,*this)
                                              : xr_r1_detect_static_sector(P,Sectors_xrc,rmPortals,static_model,*this);
        if (actual != entry.sector) ++cache_mismatches;
        return entry.sector = actual;
    }
    CopyMemory(entry.point,point,sizeof(point));
    entry.sector = trace.start ? xr_r1_detect_static_sector(P,measured,rmPortals,static_model,*this)
                               : xr_r1_detect_static_sector(P,Sectors_xrc,rmPortals,static_model,*this);
    entry.cached = true;
    return entry.sector;
#else
    return xr_r1_detect_static_sector(P,Sectors_xrc,rmPortals,
        g_pGameLevel->ObjectSpace.GetStaticModel(),*this);
#endif
}
