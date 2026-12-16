#pragma once

namespace dds_open_breakdown {
    struct Cost {
        u64 lookup, validate, allocate, read, reader;
    };

    extern "C" void xr_dds_open_begin();
    extern "C" void xr_dds_open_finish(Cost* out);
}
