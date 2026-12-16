#pragma once

namespace spatial_origin {
    enum { Capacity = 8 };
    struct Sample {
        const char* type;
        const void* first_object;
        u32 flags, count, first_frame, last_frame;
        bool multiple_objects, has_sector;
        u32 point[3], sphere[3], radius;
    };
    struct Snapshot {
        Sample entries[Capacity];
        u32 count, overflow;
    };
}

extern "C" void xr_spatial_origin_begin();
extern "C" void xr_spatial_origin_end(spatial_origin::Snapshot* out);
