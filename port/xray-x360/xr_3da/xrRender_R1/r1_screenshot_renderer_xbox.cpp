#include "stdafx.h"
#ifdef _XBOX
#include "../xr_effgamma.h"
#include "../xrImage_Resampler.h"
#include "r1_screenshot_capture_xbox.h"
#include "r1_screenshot_image.h"
namespace {
bool write_screenshot(LPCSTR name,bool alias,const void* bytes,u32 size)
{
    IWriter* file=alias?FS.w_open("$screenshots$",name):FS.w_open(name);
    if(!file){Msg("! Screenshot cannot open output: %s",name);return false;}
    file->w(bytes,size);FS.w_close(file);return true;
}
}
void CRender::Screenshot(IRender_interface::ScreenshotMode mode,LPCSTR name)
{
    if(!Device.b_is_Ready)return;
    if(!psDeviceFlags.test(rsFullscreen)){Log("~ Can't capture screen while in windowed mode...");return;}
    if(mode!=SM_NORMAL&&mode!=SM_FOR_GAMESAVE&&mode!=SM_FOR_LEVELMAP&&mode!=SM_FOR_CUBEMAP){Msg("! Unsupported screenshot mode: %u",u32(mode));return;}
    if(mode!=SM_NORMAL&&(!name||!name[0])){Log("! Screenshot requires a filename or postfix");return;}
    xr_vector<u32> image;u32 width=0,height=0;HRESULT hr=xr_r1_screenshot_front_xbox(HW.pDevice,image,width,height);
    if(FAILED(hr)){Msg("! Screenshot capture failed: %08x",u32(hr));return;}
    D3DGAMMARAMP gamma;Device.Gamma.GenLUT(gamma);
    xr_r1_screenshot_apply_gamma(image,gamma);
    string64 stamp;string_path path;
    if(mode==SM_NORMAL||mode==SM_FOR_GAMESAVE){
        ID3DXBuffer* encoded=NULL;hr=xr_r1_screenshot_encode_xbox(HW.pDevice,image,width,height,mode==SM_FOR_GAMESAVE,&encoded);
        if(FAILED(hr)){Msg("! Screenshot encoding failed mode=%u hr=%08x",u32(mode),u32(hr));return;}
        if(mode==SM_NORMAL){sprintf_s(path,sizeof(path),"ss_%s_%s_(%s).jpg",Core.UserName,timestamp(stamp),g_pGameLevel?g_pGameLevel->name().c_str():"mainmenu");write_screenshot(path,true,encoded->GetBufferPointer(),encoded->GetBufferSize());}
        else write_screenshot(name,false,encoded->GetBufferPointer(),encoded->GetBufferSize());
        encoded->Release();
        if(mode==SM_FOR_GAMESAVE||!strstr(Core.Params,"-ss_tga"))return;
        sprintf_s(path,sizeof(path),"ssq_%s_%s_(%s).tga",Core.UserName,timestamp(stamp),g_pGameLevel?g_pGameLevel->name().c_str():"mainmenu");
    }else{
        if(height>0xffffffffu/4/height){Log("! Screenshot square extent invalid");return;}
        xr_vector<u32> square(height*height);imf_Process(&square[0],height,height,&image[0],width,height,imf_lanczos3);image.swap(square);width=height;
        sprintf_s(path,sizeof(path),"ss_%s_%s_#%s.tga",Core.UserName,timestamp(stamp),name);
    }
    xr_vector<u8> tga;if(!xr_r1_screenshot_tga24(image,width,height,tga)){Log("! Screenshot TGA extent invalid");return;}
    write_screenshot(path,true,&tga[0],u32(tga.size()));
}
#endif
