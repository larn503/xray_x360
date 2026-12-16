// Included by the genuine DEBUG backend owner only. Windows keeps its UP path.
#include "ResourceManager.h"
#include "xrRender_R1/r1_ff_vertex.h"

namespace {
struct debug_buffers_xbox {
    IDirect3DVertexBuffer9* vertices;
    IDirect3DIndexBuffer9* indices;
    debug_buffers_xbox(): vertices(NULL), indices(NULL) {}
    ~debug_buffers_xbox()
    {
        if (!vertices && !indices) return;
        // These buffers are not retained by the shared streams. Their last
        // draw must finish before releasing the native allocation.
        HW.pDevice->BlockUntilIdle();
        const ULONG vrefs = vertices ? vertices->Release() : 0;
        const ULONG irefs = indices ? indices->Release() : 0;
        Msg("R1_DEBUG_TEMP_RELEASE vertex_refs=%u index_refs=%u", u32(vrefs), u32(irefs));
        R_ASSERT2(!vrefs && !irefs, "Temporary native debug buffers remain referenced");
    }
};

bool debug_element_count_xbox(D3DPRIMITIVETYPE type, int primitives, u32& count)
{
    if (primitives <= 0) return false;
    const u64 p = u32(primitives);
    u64 result = 0;
    switch (type) {
    case D3DPT_POINTLIST: result = p; break;
    case D3DPT_LINELIST: result = 2*p; break;
    case D3DPT_LINESTRIP: result = p+1; break;
    case D3DPT_TRIANGLELIST: result = 3*p; break;
    case D3DPT_TRIANGLESTRIP: case D3DPT_TRIANGLEFAN: result = p+2; break;
    default: return false;
    }
    // Both the index stream and vertex byte extents must fit their u32 APIs.
    if (result > u32(-1)/sizeof(FVF::L)) return false;
    count = u32(result);
    return true;
}

void debug_draw_xbox(CBackend& backend, D3DPRIMITIVETYPE type,
    FVF::L* vertices, int vertex_count, u16* indices, int primitives)
{
    typedef char vertex_size_check[(sizeof(FVF::L) == 16) ? 1 : -1];
    typedef char position_offset_check[(offsetof(FVF::L, p) == 0) ? 1 : -1];
    typedef char color_offset_check[(offsetof(FVF::L, color) == 12) ? 1 : -1];
    u32 elements = 0;
    const bool valid = vertices && debug_element_count_xbox(type, primitives, elements) &&
        vertex_count > 0 && u32(vertex_count) <= u32(-1)/sizeof(FVF::L) &&
        (indices || u32(vertex_count) == elements);
    R_ASSERT2(valid, "Invalid native debug draw topology/count/vertices");
    if (!valid) return;
    if (indices) {
        for (u32 i = 0; i < elements; ++i) {
            R_ASSERT2(indices[i] < u32(vertex_count), "Native debug draw index exceeds vertices");
            if (indices[i] >= u32(vertex_count)) return;
        }
    }
    const D3DVERTEXELEMENT9 declaration[] = {
        {0, 0, D3DDECLTYPE_FLOAT3, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_POSITION, 0},
        {0, 12, D3DDECLTYPE_D3DCOLOR, D3DDECLMETHOD_DEFAULT, D3DDECLUSAGE_COLOR, 0},
        D3DDECL_END()
    };
    const u32 vertex_bytes = u32(vertex_count)*sizeof(FVF::L);
    const u32 index_bytes = indices ? elements*sizeof(u16) : 0;
    IDirect3DVertexBuffer9* vertex_buffer = backend.Vertex.Buffer();
    IDirect3DIndexBuffer9* index_buffer = indices ? backend.Index.Buffer() : NULL;
    R_ASSERT2(vertex_buffer && (!indices || index_buffer), "Native debug streams are not initialized");
    D3DVERTEXBUFFER_DESC vd;
    R_CHK(vertex_buffer->GetDesc(&vd));
    debug_buffers_xbox temporary;
    if (vertex_bytes > vd.Size) {
        R_CHK(HW.pDevice->CreateVertexBuffer(vertex_bytes, D3DUSAGE_WRITEONLY, 0,
            D3DPOOL_DEFAULT, &temporary.vertices, NULL));
        vertex_buffer = temporary.vertices;
    }
    if (indices) {
        D3DINDEXBUFFER_DESC id;
        R_CHK(index_buffer->GetDesc(&id));
        if (index_bytes > id.Size) {
            R_CHK(HW.pDevice->CreateIndexBuffer(index_bytes, D3DUSAGE_WRITEONLY,
                D3DFMT_INDEX16, D3DPOOL_DEFAULT, &temporary.indices, NULL));
            index_buffer = temporary.indices;
        }
    }
    if (temporary.vertices || temporary.indices)
        Msg("R1_DEBUG_TEMP_ALLOC vertex_bytes=%u index_bytes=%u vertex_temporary=%u index_temporary=%u",
            vertex_bytes, index_bytes, temporary.vertices ? 1u : 0u, temporary.indices ? 1u : 0u);
    ref_geom geometry;
    const bool created = geometry.create_xbox(declaration, 3, sizeof(FVF::L),
        xr_r1_ff_vertex::object_position, vertex_buffer, index_buffer);
    R_ASSERT2(created, "Native debug draw geometry creation failed");
    if (!created) return;
    u32 vertex_offset = 0, index_offset = 0;
    void* vertex_data = NULL;
    if (temporary.vertices) R_CHK(vertex_buffer->Lock(0, 0, &vertex_data, 0));
    else vertex_data = backend.Vertex.Lock(u32(vertex_count), sizeof(FVF::L), vertex_offset);
    CopyMemory(vertex_data, vertices, vertex_bytes);
    if (temporary.vertices) R_CHK(vertex_buffer->Unlock());
    else backend.Vertex.Unlock(u32(vertex_count), sizeof(FVF::L));
    if (indices) {
        u16* index_data = NULL;
        if (temporary.indices) R_CHK(index_buffer->Lock(0, 0, (void**)&index_data, 0));
        else index_data = backend.Index.Lock(elements, index_offset);
        CopyMemory(index_data, indices, index_bytes);
        if (temporary.indices) R_CHK(index_buffer->Unlock());
        else backend.Index.Unlock(elements);
    }
    // Keep the selected material and transforms through preparation and draw.
    // OnFrameEnd before Render would erase the state needed to generate FF VS/PS.
    backend.set_Geometry(geometry);
    if (indices)
        backend.Render(type, vertex_offset, 0, u32(vertex_count), index_offset, u32(primitives));
    else {
        const u32 previous_vertices = backend.stat.verts;
        backend.Render(type, vertex_offset, u32(primitives));
        // The generic nonindexed counter assumes triangles; debug lines/fans
        // have their validated element count available here.
        backend.stat.verts = previous_vertices + u32(vertex_count);
    }
    // Preserve the original debug path's invalidated-cache postcondition and
    // unbind the declaration before the temporary geometry releases its owner.
    backend.OnFrameEnd();
    geometry.destroy();
}
}
