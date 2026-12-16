#pragma once
#include "r1_ff_pixel.h"

struct xr_r1_ff_vertex {
    // Logical engine coordinate spaces; no SDK fixed-function enum aliases.
    enum space { object_position=0, screen_rhw=1, clip_position=2 };
    unsigned coordinates,position_components,color_mask,texcoord_mask;
};
struct xr_r1_ff_vertex_error {
    enum reason { ok=0,null_argument,bad_count,bad_end,bad_stream,bad_method,
        bad_type,bad_usage,bad_extent,duplicate_semantic,bad_position,
        bad_coordinates,bad_texcoord,bad_transform,bad_pixel,small_buffer };
    unsigned code,element,field,value;
};
enum xr_r1_ff_layout {
    xr_r1_ff_tl0uv=0,xr_r1_ff_tl=1,xr_r1_ff_tl2uv=2,
    xr_r1_ff_tl4uv=3,xr_r1_ff_lit=4
};

// Count includes the terminator. All outputs are atomic on failure.
bool xr_r1_ff_layout_declaration(unsigned layout,D3DVERTEXELEMENT9* elements,
    unsigned capacity,unsigned* count,unsigned* stride);
bool xr_r1_ff_vertex_inspect(const D3DVERTEXELEMENT9* elements,unsigned count,
    unsigned stride,unsigned coordinates,xr_r1_ff_vertex* output,
    xr_r1_ff_vertex_error* error);
bool xr_r1_ff_vertex_source(const xr_r1_ff_vertex* vertex,
    const xr_r1_ff_pixel* pixel,char* output,unsigned capacity,
    xr_r1_ff_vertex_error* error);
HRESULT xr_r1_ff_vertex_compile(const xr_r1_ff_vertex* vertex,
    const xr_r1_ff_pixel* pixel,ID3DXBuffer** code,ID3DXBuffer** errors,
    ID3DXConstantTable** constants,xr_r1_ff_vertex_error* error);
