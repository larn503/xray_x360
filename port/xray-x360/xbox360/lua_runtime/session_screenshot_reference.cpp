#include "../../xr_3da/stdafx.h"
#pragma warning(push)
#pragma warning(disable:4995)
#include <d3dx9.h>
#pragma warning(pop)
#include "../../xr_3da/xrImage_Resampler.h"
#include "../../xr_3da/xrRender_R1/r1_screenshot_image.h"
namespace {
u32 checks=0,failures=0;FILE* trace=NULL;
void check(bool good,LPCSTR name){++checks;if(!good)++failures;fprintf(trace,"CHECK %s name=%s index=%u\n",good?"PASS":"FAIL",name,checks);}
u32 expected(u32 x,u32 y){const u32 colors[]={0xffdeac10u,0xff1034acu,0xff00f080u,0xfffca030u};return colors[(y>=24?2:0)+(x>=32?1:0)];}
bool save(LPCSTR name,const xr_vector<u8>& bytes){FILE* f=fopen(name,"wb");if(!f)return false;bool ok=fwrite(&bytes[0],1,bytes.size(),f)==bytes.size();const int flushed=fflush(f),closed=fclose(f);return ok&&!flushed&&!closed;}
}
int main(){trace=fopen("session_screenshot_reference.txt","wb");if(!trace)return 2;Core._initialize("screenshot_reference",NULL,FALSE);
{
 xr_vector<u32> image(64*48);for(u32 y=0;y<48;++y)for(u32 x=0;x<64;++x)image[y*64+x]=expected(x,y);
 xr_vector<u8> tga;check(xr_r1_screenshot_tga24(image,64,48,tga),"production_tga_valid");check(save("capture_backend.tga",tga),"production_tga_saved");
 // Independent reference LUT, not a replacement CGammaControl owner.
 // Genuine native GenLUT is independently compared with this fixed formula.
 D3DGAMMARAMP lut;for(u32 i=0;i<256;++i){double c=1.05*pow(double(i)/255,1./(1.3+.00001))*65535+(.4-.5)*32768-.55*32768+16384;const double balances[]={.9,1.,.75};u16* channels[]={lut.red,lut.green,lut.blue};for(u32 j=0;j<3;++j){double v=floor(c*balances[j]);if(v<0)v=0;if(v>65535)v=65535;channels[j][i]=u16(v);}}xr_vector<u32> actual=image;xr_r1_screenshot_apply_gamma(actual,lut);
 check(actual!=image,"actual_gamma_changes_pixels");check(xr_r1_screenshot_tga24(actual,64,48,tga),"gamma_tga_valid");check(save("capture_gamma.tga",tga),"gamma_tga_saved");
 xr_vector<u32> square(48*48);imf_Process(&square[0],48,48,&image[0],64,48,imf_lanczos3);check(xr_r1_screenshot_tga24(square,48,48,tga),"actual_Lanczos_square_valid");check(save("capture_square.tga",tga),"actual_Lanczos_square_saved");
 xr_vector<u8> before=tga;check(!xr_r1_screenshot_tga24(image,0,48,tga)&&tga==before,"zero_TGA_rejected_atomic");check(!xr_r1_screenshot_tga24(image,65,48,tga)&&tga==before,"short_TGA_pixels_rejected_atomic");check(!xr_r1_screenshot_tga24(image,65536,65536,tga)&&tga==before,"oversize_TGA_rejected_atomic");
}
Core._destroy();fprintf(trace,"SCREENSHOT_REFERENCE_RESULT checks=%u failures=%u\n",checks,failures);const int flushed=fflush(trace),closed=fclose(trace);return failures||flushed||closed?1:0;}
