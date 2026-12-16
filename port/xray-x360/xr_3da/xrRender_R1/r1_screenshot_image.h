#pragma once
// CPU image is an array of numeric 0xAARRGGBB words on either architecture.
// Serialize TGA fields/channels explicitly; a native struct or byte memcpy
// would reverse the dimensions and colors on Xenon.
inline bool xr_r1_screenshot_tga24(const xr_vector<u32>& pixels,u32 width,u32 height,xr_vector<u8>& output)
{
    if(!width||!height||width>65535||height>65535||height>(0xffffffffu-18)/3/width||pixels.size()!=width*height)return false;
    xr_vector<u8> encoded(18+width*height*3,0);encoded[2]=2;
    encoded[12]=u8(width);encoded[13]=u8(width>>8);encoded[14]=u8(height);encoded[15]=u8(height>>8);encoded[16]=24;encoded[17]=32;
    for(u32 i=0;i<width*height;++i){const u32 color=pixels[i];encoded[18+i*3]=u8(color);encoded[19+i*3]=u8(color>>8);encoded[20+i*3]=u8(color>>16);}
    output.swap(encoded);return true;
}

inline void xr_r1_screenshot_apply_gamma(xr_vector<u32>& image,const D3DGAMMARAMP& gamma)
{
    for(u32 i=0;i<image.size();++i){const u32 color=image[i];image[i]=color_xrgb(gamma.red[color_get_R(color)]/256,gamma.green[color_get_G(color)]/256,gamma.blue[color_get_B(color)]/256);}
}
