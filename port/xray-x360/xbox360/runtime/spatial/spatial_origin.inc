#include <typeinfo>
#include "spatial_origin.h"
#include "sector_finite.h"

namespace {
    spatial_origin::Snapshot origins;
    DWORD origin_thread;

    void sample_invalid_sector_origin(const ISpatial& object, const Fvector& position)
    {
        if (!origin_thread) return;
        u32 point[3];
        CopyMemory(point,&position,sizeof(point));
        if (xr_sector_point::finite(point) || GetCurrentThreadId()!=origin_thread) return;

        const char* type=typeid(object).raw_name();
        for (u32 i=0;i<origins.count;++i) {
            spatial_origin::Sample& s=origins.entries[i];
            if (s.type==type && s.flags==object.spatial.type) {
                ++s.count;
                s.last_frame=Device.dwFrame;
                if (s.first_object!=&object) s.multiple_objects=true;
                return;
            }
        }
        if (origins.count==spatial_origin::Capacity) {
            ++origins.overflow;
            return;
        }
        spatial_origin::Sample& s=origins.entries[origins.count++];
        s.type=type;
        s.first_object=&object;
        s.flags=object.spatial.type;
        s.count=1;
        s.first_frame=s.last_frame=Device.dwFrame;
        s.has_sector=object.spatial.sector!=NULL;
        CopyMemory(s.point,point,sizeof(point));
        CopyMemory(s.sphere,&object.spatial.sphere.P,sizeof(s.sphere));
        CopyMemory(&s.radius,&object.spatial.sphere.R,sizeof(s.radius));
    }
}

extern "C" void xr_spatial_origin_begin()
{
    ZeroMemory(&origins,sizeof(origins));
    origin_thread=GetCurrentThreadId();
}

extern "C" void xr_spatial_origin_end(spatial_origin::Snapshot* out)
{
    origin_thread=0;
    if (out) *out=origins;
}
