#include "sector_trace.h"

namespace {
    bool tracing_sector;
    sector_trace::Sample sector_frame;

    u64 sector_tick()
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return now.QuadPart;
    }

    struct SectorTrace {
        const Fvector& point;
        const u64 start;
        sector_trace::Ray portal, world;
        bool cache_hit, invalid_point;

        explicit SectorTrace(const Fvector& origin) : point(origin), start(tracing_sector ? sector_tick() : 0), cache_hit(false), invalid_point(false)
        {
            ZeroMemory(&portal, sizeof(portal));
            ZeroMemory(&world, sizeof(world));
        }

        ~SectorTrace()
        {
            if (!start) return;
            const u64 elapsed=sector_tick()-start;
            ++sector_frame.calls;
            if (cache_hit) ++sector_frame.hits;
            if (invalid_point) ++sector_frame.invalid;
            sector_frame.ticks+=elapsed;
            sector_frame.portal.calls+=portal.calls;
            sector_frame.portal.ticks+=portal.ticks;
            sector_frame.world.calls+=world.calls;
            sector_frame.world.ticks+=world.ticks;
            if (elapsed>sector_frame.worst) {
                sector_frame.worst=elapsed;
                sector_frame.worst_portal=portal.ticks;
                sector_frame.worst_world=world.ticks;
                sector_frame.worst_hit=cache_hit;
                CopyMemory(sector_frame.point,&point,sizeof(sector_frame.point));
            }
        }
    };

    class MeasuredSectorCollider {
        xrXRC& collider;
        const CDB::MODEL* portal_model;
        SectorTrace& sample;

    public:
        MeasuredSectorCollider(xrXRC& value,const CDB::MODEL* portals,SectorTrace& trace)
            : collider(value),portal_model(portals),sample(trace) {}

        void ray_options(u32 options) { collider.ray_options(options); }
        CDB::RESULT* r_begin() { return collider.r_begin(); }
        int r_count() { return collider.r_count(); }

        void ray_query(const CDB::MODEL* model,const Fvector& origin,const Fvector& direction,float range)
        {
            const u64 before=sector_tick();
            collider.ray_query(model,origin,direction,range);
            sector_trace::Ray& ray=model==portal_model ? sample.portal : sample.world;
            ray.ticks+=sector_tick()-before;
            ++ray.calls;
        }
    };
}

extern "C" void xr_sector_trace_configure(bool enabled)
{
    tracing_sector=enabled;
    ZeroMemory(&sector_frame,sizeof(sector_frame));
}

extern "C" void xr_sector_trace_take(sector_trace::Sample* out)
{
    *out=sector_frame;
    ZeroMemory(&sector_frame,sizeof(sector_frame));
}
