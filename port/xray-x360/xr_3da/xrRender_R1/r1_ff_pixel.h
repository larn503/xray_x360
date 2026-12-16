#pragma once

#include <d3dx9.h>

// Pixel combiner only. Coordinates are the eight stage outputs of the vertex
// pipeline, not raw mesh UV sets. Lighting, fog and texture matrices belong to
// the vertex/pass owners; successful pixel compilation does not implement them.
struct xr_r1_ff_stage {
    unsigned color_op,alpha_op;
    unsigned color_arg[3],alpha_arg[3]; // D3DTSS_*ARG0, *ARG1, *ARG2
    unsigned texcoord_index,transform_flags;
    // no_texture means missing/unknown metadata, not a proven empty binding.
    enum texture_type { no_texture=0, texture_2d=1, texture_cube=2,
        texture_volume=3, null_binding=4 };
    unsigned texture;
};
struct xr_r1_ff_pixel {
    xr_r1_ff_stage stages[8];
    unsigned factor; // immutable captured A8R8G8B8, specialized into this program
};
struct xr_r1_ff_error {
    enum reason { ok=0,null_argument,bad_operation,bad_argument,bad_texture,
        missing_texture,disabled_alpha,bad_stage,bad_state,small_buffer };
    unsigned code,stage,field,value;
};
struct xr_r1_ff_usage {
    unsigned stages,texture_mask;
};

void xr_r1_ff_pixel_defaults(xr_r1_ff_pixel& recipe);
bool xr_r1_ff_pixel_validate(const xr_r1_ff_pixel* recipe,
    xr_r1_ff_usage* usage,xr_r1_ff_error* error);
// Output and usage are unchanged on failure; error is optional. The bounded
// source generator does not allocate, bind resources or touch a device.
bool xr_r1_ff_pixel_source(const xr_r1_ff_pixel* recipe,char* output,
    unsigned capacity,xr_r1_ff_usage* usage,xr_r1_ff_error* error);
HRESULT xr_r1_ff_pixel_compile(const xr_r1_ff_pixel* recipe,
    ID3DXBuffer** code,ID3DXBuffer** errors,xr_r1_ff_error* error);

#ifdef _XBOX
class SimulatorStates;
// Reads actual immutable commands. Render/sampler commands remain with their
// original owner. No SDK fixed-function call, state application or shader bind.
bool xr_r1_ff_pixel_capture(const SimulatorStates& states,
    const unsigned (&textures)[8],xr_r1_ff_pixel* output,xr_r1_ff_error* error);
#endif
