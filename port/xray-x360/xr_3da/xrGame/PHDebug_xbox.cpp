#include "stdafx.h"
#if defined(XR_PHYSICS_RUNTIME) && (defined(_XBOX) || defined(XR_PHYSICS_HOST_REFERENCE)) && defined(DEBUG)
#include "PHWorld.h"
#include "PHRuntimeServices.h"
#include "PHDebug.h"
#include "PHDebug_xbox.h"
#include "ExtendedGeom.h"

// Real physics counters retain the names used by the production algorithms.
Flags32 ph_dbg_draw_mask={0},ph_dbg_draw_mask1={0};
bool draw_frame=false;
u32 dbg_bodies_num=0,dbg_joints_num=0,dbg_islands_num=0,dbg_contacts_num=0;
u32 dbg_tries_num=0,dbg_saved_tries_for_active_objects=0,dbg_total_saved_tries=0;
u32 dbg_reused_queries_per_step=0,dbg_new_queries_per_step=0;
float dbg_vel_collid_damage_to_display=7.f;
LPCSTR dbg_trace_object=NULL;
extern CPHWorld* ph_world;
namespace {
    const u32 capacity=128;
    ph_debug_record records[capacity];
    ph_debug_counters counters={0};
    u32 next_record=0;
    string64 tracked_object;
    ph_debug_record& append(ph_debug_kind kind,u32 color=0)
    {
        ph_debug_record& r=records[next_record];
        next_record=(next_record+1)%capacity;
        if(counters.stored==capacity)++counters.dropped;else ++counters.stored;
        ZeroMemory(&r,sizeof(r));r.kind=kind;r.color=color;r.time_ms=ph_time_ms();
        if(kind==ph_dbg_text)++counters.text_records;else ++counters.geometry_records;
        return r;
    }
}
ph_debug_counters ph_debug_snapshot() { return counters; }
const ph_debug_record& ph_debug_record_at(u32 index)
{
    R_ASSERT(index<counters.stored);
    return records[(next_record+capacity-counters.stored+index)%capacity];
}
void DBG_DrawLine(const Fvector& a,const Fvector& b,u32 color)
{
    ph_debug_record& r=append(ph_dbg_line,color);r.p[0]=a;r.p[1]=b;
}
void DBG_DrawPoint(const Fvector& p,float size,u32 color)
{
    ph_debug_record& r=append(ph_dbg_point,color);r.p[0]=p;r.parameter=size;
}
void DBG_DrawTri(CDB::TRI* t,const Fvector* vertices,u32 color)
{
    R_ASSERT(t&&vertices);ph_debug_record& r=append(ph_dbg_triangle,color);
    for(u32 i=0;i<3;++i)r.p[i]=vertices[t->verts[i]];
}
void DBG_DrawTri(CDB::RESULT* t,u32 color)
{
    R_ASSERT(t);ph_debug_record& r=append(ph_dbg_triangle,color);
    for(u32 i=0;i<3;++i)r.p[i]=t->verts[i];
}
void DBG_DrawAABB(const Fvector& centre,const Fvector& half_size,u32 color)
{
    ph_debug_record& r=append(ph_dbg_box,color);r.p[0]=centre;r.p[1]=half_size;
}
void DBG_DrawOBB(const Fmatrix& transform,const Fvector half_size,u32 color)
{
    Fvector corners[8];
    for(u32 i=0;i<8;++i) {
        corners[i].set(i&1?half_size.x:-half_size.x,i&2?half_size.y:-half_size.y,i&4?half_size.z:-half_size.z);
        transform.transform_tiny(corners[i]);
    }
    for(u32 i=0;i<8;++i)
        for(u32 axis=1;axis<=4;axis<<=1)
            if(!(i&axis))DBG_DrawLine(corners[i],corners[i|axis],color);
}
void DBG_DrawPHObject(CPHObject* obj)
{
    if(ph_dbg_draw_mask.test(phDbgDrawEnabledAABBS)) {
        R_ASSERT(obj);DBG_DrawAABB(obj->spatial.sphere.P,obj->AABB,0xffff0000);
    }
}
void DBG_DrawContact(dContact& contact)
{
    ph_debug_record& r=append(ph_dbg_contact);
    r.p[0]=cast_fv(contact.geom.pos);r.p[1]=cast_fv(contact.geom.normal);
    r.parameter=contact.geom.depth;
}
void DBG_OpenCashedDraw() { append(ph_dbg_cache_begin); }
void DBG_ClosedCashedDraw(u32 lifetime_ms)
{
    append(ph_dbg_cache_end).parameter=float(lifetime_ms);
}
void _cdecl DBG_OutText(LPCSTR format,...)
{
    ph_debug_record& r=append(ph_dbg_text);va_list args;va_start(args,format);
    _vsnprintf(r.text,sizeof(r.text),format,args);va_end(args);
    r.text[sizeof(r.text)-1]=0;
}
void DBG_DrawFrameStart()
{
    ++counters.frame_starts;
    dbg_tries_num=0;dbg_saved_tries_for_active_objects=0;
}
void DBG_DrawStatBeforeFrameStep()
{
    if(ph_dbg_draw_mask.test(phDbgDrawObjectStatistics)) {
        R_ASSERT(ph_world);
        DBG_OutText("Native physics objects=%u updates=%u",ph_world->ObjectsNumber(),ph_world->UpdateObjectsNumber());
    }
}
void DBG_DrawStatAfterFrameStep()
{
    if(ph_dbg_draw_mask.test(phDbgDrawObjectStatistics))
        DBG_OutText("Native physics steps=%I64u bodies=%u joints=%u islands=%u contacts=%u queries=%u/%u",
            ph_world->m_steps_num,dbg_bodies_num,dbg_joints_num,dbg_islands_num,
            dbg_contacts_num,dbg_new_queries_per_step,dbg_reused_queries_per_step);
}
void PH_DBG_Clear()
{
    ZeroMemory(records,sizeof(records));next_record=0;counters.stored=0;
    ++counters.world_clears;
}
void PH_DBG_Render()
{
    // The native mode records CPU diagnostics. Never claim to draw an overlay
    // through an absent HUD/debug renderer or silently accept that request.
    FATAL("Native physics visual debug overlay is unsupported; use CPU diagnostic records");
}
LPCSTR PH_DBG_ObjectTrack() { return dbg_trace_object; }
void PH_DBG_SetTrackObject(LPCSTR name)
{
    R_ASSERT(name&&xr_strlen(name)<sizeof(tracked_object));
    strcpy_s(tracked_object,name);dbg_trace_object=tracked_object;
}
#endif
