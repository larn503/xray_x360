#ifndef XR_CFORM_STREAM_XBOX_H
#define XR_CFORM_STREAM_XBOX_H

#if defined(_XBOX) || defined(XR_PHYSICS_HOST_REFERENCE)

#include "../xrCore/FS.h"
#include "../xrCore/stream_reader.h"
#include "../xrCDB/xrCDB.h"

// A bounded level.cform decoder for the Xbox stream reader. The output arrays
// stay owned by geometry until MODEL::build has finished copying them.
namespace xr_xbox_cform {
    const u32 header_bytes = 36;
    const u32 max_bytes = 32u * 1024u * 1024u; // retained by the original slice probes
    const u32 campaign_max_bytes = 48u * 1024u * 1024u;

    inline u32 le32(const u8* p)
    {
        return u32(p[0]) | (u32(p[1]) << 8) | (u32(p[2]) << 16) |
            (u32(p[3]) << 24);
    }

    inline bool finite_float(const u8* p, float& value)
    {
        const u32 bits = le32(p);
        if ((bits & 0x7f800000u) == 0x7f800000u) return false;
        CopyMemory(&value, &bits, sizeof(value));
        return true;
    }

    // PC CFORM packs material/shadow/wallmark in the low 16 bits and sector in
    // the high 16. XDK PowerPC bitfields in CDB::TRI use the opposite bit order.
    // Keep the stream decoder's payload raw for diagnostics; convert only when
    // passing file triangles to the production MODEL/material callback.
    inline u32 host_payload(u32 raw)
    {
#ifdef _XBOX
        return ((raw & 0x3fffu) << 18) | ((raw & 0x4000u) << 3) |
            ((raw & 0x8000u) << 1) | (raw >> 16);

#else
        return raw; // Win32 native bitfields already match the PC file layout.
#endif
    }

    inline bool host_payload_layout()
    {
        CDB::TRI t;
        t.dummy = host_payload(0x12345678u);
        return t.material == 0x1678u && t.suppress_shadows == 1 &&
            t.suppress_wm == 0 && t.sector == 0x1234u;
    }

    struct geometry
    {
        Fvector* verts;
        CDB::TRI* tris;
        u8* scratch;
        u32 vert_count;
        u32 tri_count;
        Fbox bounds;

        geometry() : verts(0), tris(0), scratch(0), vert_count(0), tri_count(0) {}
        ~geometry() { release_inputs(); }
        void release_inputs() { xr_free(scratch); xr_free(tris); xr_free(verts); }
    private:
        geometry(const geometry&);
        geometry& operator=(const geometry&);
    };

    inline void convert_payloads_for_model(geometry& g)
    {
        for (u32 i = 0; i != g.tri_count; ++i)
            g.tris[i].dummy = host_payload(g.tris[i].dummy);
    }

    inline const char* load(CStreamReader& reader, geometry& g, u32 size_limit=max_bytes)
    {
        const u32 size = reader.length();
        if (reader.tell() != 0 || size < header_bytes || size > size_limit)
            return "size";
        u8 header[header_bytes];
        reader.r(header, header_bytes);
        if (le32(header) != 4) return "version";
        g.vert_count = le32(header + 4);
        g.tri_count = le32(header + 8);
        if (g.vert_count < 4 || g.tri_count < 2 ||
            g.vert_count > 0x7fffffffu || g.tri_count > 0x7fffffffu)
            return "counts";
        const u64 expected = u64(header_bytes) + u64(g.vert_count) * 12 +
            u64(g.tri_count) * 16;
        if (expected != size) return "layout";
        float low[3], high[3];
        for (u32 axis = 0; axis != 3; ++axis) {
            if (!finite_float(header + 12 + axis * 4, low[axis]) ||
                !finite_float(header + 24 + axis * 4, high[axis]) ||
                low[axis] > high[axis]) return "bounds";
        }
        g.bounds.min.set(low[0], low[1], low[2]);
        g.bounds.max.set(high[0], high[1], high[2]);

        g.verts = xr_alloc<Fvector>(g.vert_count);
        g.tris = xr_alloc<CDB::TRI>(g.tri_count);
        g.scratch = xr_alloc<u8>(4096);
        if (!g.verts || !g.tris || !g.scratch) return "model_memory";
        for (u32 base = 0; base < g.vert_count; base += 256) {
            const u32 count = g.vert_count - base < 256 ? g.vert_count - base : 256;
            reader.r(g.scratch, count * 12);
            for (u32 i = 0; i != count; ++i) {
                const u8* p = g.scratch + i * 12;
                float x, y, z;
                if (!finite_float(p, x) || !finite_float(p + 4, y) ||
                    !finite_float(p + 8, z)) return "vertex_finite";
                g.verts[base + i].set(x, y, z);
            }
        }
        for (u32 base = 0; base < g.tri_count; base += 256) {
            const u32 count = g.tri_count - base < 256 ? g.tri_count - base : 256;
            reader.r(g.scratch, count * 16);
            for (u32 i = 0; i != count; ++i) {
                const u8* p = g.scratch + i * 16;
                for (u32 corner = 0; corner != 3; ++corner) {
                    const u32 index = le32(p + corner * 4);
                    if (index >= g.vert_count) return "triangle_index";
                    g.tris[base + i].verts[corner] = index;
                }
                g.tris[base + i].dummy = le32(p + 12);
            }
        }
        return reader.eof() ? 0 : "layout";
    }
}

#endif // _XBOX
#endif // XR_CFORM_STREAM_XBOX_H
