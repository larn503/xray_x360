#pragma once
#include <xgraphics.h>

namespace xr_preview_bmp {
    enum { width = 1280, height = 720, band_rows = 8 };

    inline void put32(BYTE* p, DWORD value)
    {
        for (unsigned i = 0; i != 4; ++i) p[i] = BYTE(value >> (8*i));
    }

    inline HRESULT write_bytes(HANDLE file, const void* data, DWORD count)
    {
        DWORD written = 0;
        if (!WriteFile(file, data, count, &written, NULL))
            return HRESULT_FROM_WIN32(GetLastError());
        return written == count ? S_OK : HRESULT_FROM_WIN32(ERROR_WRITE_FAULT);
    }

    inline HRESULT write_pixels(HANDLE file, const void* tiled, bool little)
    {
        BYTE header[54] = {0};
        header[0] = 'B'; header[1] = 'M';
        put32(header+2, sizeof(header) + width*height*4);
        put32(header+10, sizeof(header));
        put32(header+14, 40);
        put32(header+18, width); put32(header+22, height);
        header[26] = 1; header[28] = 32;
        put32(header+34, width*height*4);
        HRESULT hr = write_bytes(file, header, sizeof(header));
        // The campaign observer takes captures synchronously on the render thread.
        static DWORD band[band_rows][width];
        for (int bottom = height; SUCCEEDED(hr) && bottom > 0; ) {
            const int rows = bottom < band_rows ? bottom : band_rows;
            for (int i = 0; i < rows; ++i) {
                const RECT source = {0, bottom-1-i, width, bottom-i};
                XGUntileSurface(band[i], width*4, NULL, tiled, width, height, &source, 4);
                for (unsigned x = 0; x < width; ++x) {
                    DWORD color = band[i][x];
                    if (little) color = _byteswap_ulong(color);
                    put32(reinterpret_cast<BYTE*>(&band[i][x]), color);
                }
            }
            hr = write_bytes(file, band, rows*sizeof(band[0]));
            bottom -= rows;
        }
        return hr;
    }

#ifdef _XBOX
    inline HRESULT capture(IDirect3DDevice9* device, const char* path, u32& w, u32& h)
    {
        if (!device) return E_INVALIDARG;
        IDirect3DTexture9* front = NULL;
        HRESULT hr = device->GetFrontBuffer(&front);
        if (FAILED(hr)) return hr;
        if (!front) return E_FAIL;
        D3DSURFACE_DESC desc;
        hr = front->GetLevelDesc(0, &desc);
        bool little = false;
        if (SUCCEEDED(hr)) {
            w = desc.Width; h = desc.Height;
            little = desc.Format == D3DFMT_LE_X8R8G8B8 || desc.Format == D3DFMT_LE_A8R8G8B8;
            if (w != width || h != height || (!little && desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8))
                hr = D3DERR_INVALIDCALL;
        }
        HANDLE file = INVALID_HANDLE_VALUE;
        if (SUCCEEDED(hr)) {
            file = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
            if (file == INVALID_HANDLE_VALUE) hr = HRESULT_FROM_WIN32(GetLastError());
        }
        if (SUCCEEDED(hr)) {
            device->BlockUntilIdle();
            D3DLOCKED_RECT lock;
            hr = front->LockRect(0, &lock, NULL, D3DLOCK_READONLY);
            if (SUCCEEDED(hr)) {
                hr = lock.pBits ? write_pixels(file, lock.pBits, little) : E_FAIL;
                const HRESULT unlocked = front->UnlockRect(0);
                if (SUCCEEDED(hr)) hr = unlocked;
            }
        }
        front->Release();
        if (file != INVALID_HANDLE_VALUE) {
            if (!CloseHandle(file) && SUCCEEDED(hr)) hr = HRESULT_FROM_WIN32(GetLastError());
            if (FAILED(hr)) DeleteFileA(path);
        }
        return hr;
    }
#endif
}
