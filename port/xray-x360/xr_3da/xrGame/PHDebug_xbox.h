#ifndef PH_DEBUG_XBOX_H
#define PH_DEBUG_XBOX_H
#if defined(XR_PHYSICS_RUNTIME) && (defined(_XBOX) || defined(XR_PHYSICS_HOST_REFERENCE)) && defined(DEBUG)
// CPU diagnostic records, not an on-screen physics overlay.
enum ph_debug_kind { ph_dbg_line,ph_dbg_triangle,ph_dbg_box,ph_dbg_contact,
    ph_dbg_point,ph_dbg_text,ph_dbg_cache_begin,ph_dbg_cache_end };
struct ph_debug_record {
    ph_debug_kind kind;
    u32 color,time_ms;
    Fvector p[3];
    float parameter;
    char text[128];
};
struct ph_debug_counters {
    u32 frame_starts,world_clears,text_records,geometry_records,dropped,stored;
};
ph_debug_counters ph_debug_snapshot();
const ph_debug_record& ph_debug_record_at(u32 chronological_index);
#endif
#endif
