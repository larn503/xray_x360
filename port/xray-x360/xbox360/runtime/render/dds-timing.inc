#pragma once

namespace dds_timing {
    enum Stage {
        FirstBind,
        DeviceBind,
        StreamOpen,
        StreamRead,
        SurfaceCreate,
        SurfaceLock,
        TailConversion,
        CompactUpload,
        FallbackRead,
        FallbackUpload,
        Count
    };
    enum { Fields = Count * 3 };

    extern "C" void measure_dds(bool active);
    extern "C" u64 dds_scope_start();
    extern "C" u64 finish_dds_scope(unsigned stage, u64 start, u32 bytes);
    extern "C" void snapshot_dds(u64 (&out)[Fields]);

    struct Scope {
        Stage stage;
        u64 start;
        u32 bytes;

        explicit Scope(Stage value, u32 size = 0)
            : stage(value), start(dds_scope_start()), bytes(size) {}

        ~Scope()
        {
            if (start) finish_dds_scope(stage,start,bytes);
        }
    };

    template <typename Reader>
    void read(Reader* file, void* result, u32 bytes)
    {
        Scope cost(StreamRead,bytes);
        file->r(result,bytes);
    }

    template <typename Reader>
    void seek(Reader* file, u32 offset)
    {
        Scope cost(StreamRead);
        file->seek(offset);
    }
}
