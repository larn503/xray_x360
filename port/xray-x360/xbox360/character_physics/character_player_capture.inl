// Native capture APIs shared by the walking owner and real renderer regression.
static void write_le32(u8* out,u32 value)
{
    for(u32 i=0;i<4;++i){out[i]=u8(value&0xffu);value>>=8;}
}
static bool capture_frame(xrRuntimeGraphics& graphics,u32 frame)
{
    D3DVIEWPORT9 viewport;ZeroMemory(&viewport,sizeof(viewport));graphics.device_handle()->GetViewport(&viewport);
    DWORD half_pixel=0,depth_bias=0,slope_bias=0;
    graphics.device_handle()->GetRenderState(D3DRS_HALFPIXELOFFSET,&half_pixel);
    graphics.device_handle()->GetRenderState(D3DRS_DEPTHBIAS,&depth_bias);
    graphics.device_handle()->GetRenderState(D3DRS_SLOPESCALEDEPTHBIAS,&slope_bias);
    record("PLAYER_RASTER_STATE frame=%u half_pixel=%u viewport=%u,%u,%u,%u zmin=%.9g zmax=%.9g depth_bias=%08x slope_bias=%08x\n",
        frame,half_pixel,viewport.X,viewport.Y,viewport.Width,viewport.Height,viewport.MinZ,viewport.MaxZ,depth_bias,slope_bias);
    const u32 width=640,height=360;DWORD* pixels=xr_alloc<DWORD>(width*height);
    if(!pixels)return false;
    bool valid=graphics.capture(pixels,width*height);char path[128];
    sprintf_s(path,sizeof(path),"game:\\captures\\player_frame%04u.bmp",frame);
    HANDLE file=valid?CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL):INVALID_HANDLE_VALUE;
    valid=valid&&file!=INVALID_HANDLE_VALUE;
    u8 header[54]={0};header[0]='B';header[1]='M';write_le32(header+2,54+width*height*4);write_le32(header+10,54);
    write_le32(header+14,40);write_le32(header+18,width);write_le32(header+22,0u-height);header[26]=1;header[28]=32;write_le32(header+34,width*height*4);
    DWORD written=0;
    if(valid)valid=WriteFile(file,header,54,&written,NULL)&&written==54;
    u8 row[width*4];
    for(u32 y=0;valid&&y<height;++y){
        for(u32 x=0;x<width;++x)write_le32(row+4*x,pixels[y*width+x]);
        valid=WriteFile(file,row,sizeof(row),&written,NULL)&&written==sizeof(row);
    }
    if(file!=INVALID_HANDLE_VALUE){valid=FlushFileBuffers(file)&&valid;valid=CloseHandle(file)&&valid;}
    const u32 color_before=valid?crc32(pixels,width*height*4):0;HRESULT depth_error=S_OK;ULONG depth_refs=0;
    if(valid)valid=xr_runtime_capture_depth(graphics.device_handle(),width,height,pixels,width*height,depth_error,depth_refs);
    if(valid){
        sprintf_s(path,sizeof(path),"game:\\captures\\player_frame%04u.depth",frame);
        file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);valid=file!=INVALID_HANDLE_VALUE;
        u8 depth_header[24]={0};CopyMemory(depth_header,"XRDP",4);write_le32(depth_header+4,1);write_le32(depth_header+8,width);write_le32(depth_header+12,height);write_le32(depth_header+16,frame);write_le32(depth_header+20,24);
        if(valid)valid=WriteFile(file,depth_header,24,&written,NULL)&&written==24;
        for(u32 y=0;valid&&y<height;++y){for(u32 x=0;x<width;++x)write_le32(row+4*x,pixels[y*width+x]);valid=WriteFile(file,row,sizeof(row),&written,NULL)&&written==sizeof(row);}
        if(file!=INVALID_HANDLE_VALUE){valid=FlushFileBuffers(file)&&valid;valid=CloseHandle(file)&&valid;}
    }
    u32 color_after=0;if(valid){valid=graphics.capture(pixels,width*height);if(valid)color_after=crc32(pixels,width*height*4);}
    record("PLAYER_DEPTH_CAPTURE frame=%u saved=%u api=%08x refs=%u color_before=%08x color_after=%08x\n",frame,valid?1:0,depth_error,depth_refs,color_before,color_after);
    valid=valid&&color_before==color_after;
    xr_free(pixels);record("PLAYER_CAPTURE frame=%u saved=%u\n",frame,valid?1:0);return valid;
}

static bool save_original_image(xrRuntimeGraphics& graphics,const char* name,DWORD* captured_center=NULL)
{
    const unsigned width=640,height=360;
    DWORD* pixels=xr_alloc<DWORD>(width*height);
    if (!pixels) return false;
    if (!graphics.capture(pixels,width*height)) { xr_free(pixels);return false; }
    char path[128];sprintf_s(path,sizeof(path),"game:\\captures\\%s.bmp",name);
    HANDLE file=CreateFileA(path,GENERIC_WRITE,FILE_SHARE_READ,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    bool valid=file!=INVALID_HANDLE_VALUE;
    u8 header[54]={0};header[0]='B';header[1]='M';write_le32(header+2,54+width*height*4);write_le32(header+10,54);
    write_le32(header+14,40);write_le32(header+18,width);write_le32(header+22,0u-height);
    header[26]=1;header[28]=32;write_le32(header+34,width*height*4);
    DWORD written=0;
    if (valid) valid=WriteFile(file,header,sizeof(header),&written,NULL) && written==sizeof(header);
    u8 row[width*4];
    for (unsigned y=0;y<height && valid;++y) {
        for (unsigned x=0;x<width;++x) write_le32(row+4*x,pixels[y*width+x]);
        valid=WriteFile(file,row,sizeof(row),&written,NULL) && written==sizeof(row);
    }
    if (file!=INVALID_HANDLE_VALUE) { if (!FlushFileBuffers(file)) valid=false;if (!CloseHandle(file)) valid=false; }
    Msg("R1_ORIGINAL_CAPTURE name=%s saved=%u center=%08x",name,valid?1:0,pixels[(height/2)*width+width/2]);
    if (captured_center) *captured_center=pixels[(height/2)*width+width/2];
    xr_free(pixels);return valid;
}
