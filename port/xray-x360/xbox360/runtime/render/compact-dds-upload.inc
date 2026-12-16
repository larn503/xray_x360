namespace {
    DWORD texture_measure_thread;
    u64 texture_measure_totals[dds_timing::Fields];

    u64 capture_texture_tick()
    {
        LARGE_INTEGER time;
        QueryPerformanceCounter(&time);
        return time.QuadPart;
    }

    bool dds_flag(LPCSTR path)
    {
        const DWORD attrs = GetFileAttributesA(path);
        return attrs != DWORD(-1) && !(attrs & FILE_ATTRIBUTE_DIRECTORY);
    }

    bool compact_dds_enabled()
    {
        return true;
    }

    bool compact_dds_verify()
    {
        static const bool enabled = dds_flag("game:\\cordon_dds_verify.flag");
        return enabled;
    }

    bool compact_level_layout(IDirect3DTexture9* texture, u32 width, u32 height, u32 block)
    {
        D3DSURFACE_DESC desc;
        const D3DFORMAT format = block == 16 ? D3DFMT_LIN_DXT5 : D3DFMT_LIN_DXT1;
        return SUCCEEDED(texture->GetLevelDesc(0,&desc)) && desc.Format == format &&
            desc.Width == width && desc.Height == height;
    }

    // Preserve the source pitch and little-endian DDS header, including the
    // authored mip bytes. The scratch extent excludes tiers skipped by LOD.
    bool upload_compact_dds(IDirect3DDevice9* device, DdsStreamInput* file, const BYTE* header,
        unsigned width, unsigned height, unsigned levels, unsigned block,
        IDirect3DTexture9*& acquired, compact_tail::ArchiveReader* exact, LPCSTR path, u32 offset)
    {
        const unsigned header_size = 128;
        const unsigned payload_size = exact ? exact->length()-offset : file->length()-file->tell();
        const unsigned size = header_size + payload_size;
        BYTE* data = xr_alloc<BYTE>(size);
        if (!data) return false;

        CopyMemory(data,header,header_size);
        write_dds_u32(data+12,height);
        write_dds_u32(data+16,width);
        write_dds_u32(data+20,dxt_level_bytes(width,height,block));
        write_dds_u32(data+28,levels);
        if (exact) {
            bool read;
            {
                dds_timing::Scope cost(dds_timing::StreamRead,payload_size);
                read = exact->read(offset,data+header_size,payload_size);
            }
            if (read && compact_tail::mode==2) {
                ++compact_tail::totals[compact_tail::Checked];
                read = compact_tail::matches_stock(path,header,exact->length(),offset,data+header_size,payload_size);
                if (!read) ++compact_tail::totals[compact_tail::Different];
            }
            if (!read) {
                xr_free(data);
                return false;
            }
        } else dds_timing::read(file,data+header_size,payload_size);
        HRESULT result;
        {
            dds_timing::Scope cost(dds_timing::CompactUpload,size);
            result = xr_r1_load_dds_xbox(device,data,size,&acquired,NULL);
        }
        xr_free(data);
        if (SUCCEEDED(result) && acquired && acquired->GetLevelCount() == levels &&
            compact_level_layout(acquired,width,height,block))
            return true;

        if (acquired) {
            acquired->Release();
            acquired = NULL;
        }
        return false;
    }

    bool same_dds_level(IDirect3DTexture9* legacy, IDirect3DTexture9* compact,
        u32 level, u32 width, u32 height, u32 block)
    {
        D3DLOCKED_RECT old_lock, new_lock;
        if (FAILED(legacy->LockRect(level,&old_lock,NULL,D3DLOCK_READONLY))) return false;
        bool same = false;
        if (SUCCEEDED(compact->LockRect(level,&new_lock,NULL,D3DLOCK_READONLY))) {
            const u32 pitch = ((width+3)/4)*block;
            same = old_lock.pBits && new_lock.pBits &&
                old_lock.Pitch >= int(pitch) && new_lock.Pitch >= int(pitch);
            for (u32 y = 0; same && y < (height+3)/4; ++y) {
                const BYTE* old_row = static_cast<const BYTE*>(old_lock.pBits)+y*old_lock.Pitch;
                const BYTE* new_row = static_cast<const BYTE*>(new_lock.pBits)+y*new_lock.Pitch;
                same = memcmp(old_row,new_row,pitch)==0;
            }
            const HRESULT unlocked = compact->UnlockRect(level);
            same = same && SUCCEEDED(unlocked);
        }
        const HRESULT unlocked = legacy->UnlockRect(level);
        return same && SUCCEEDED(unlocked);
    }

    bool validate_compact_dds(IDirect3DTexture9* legacy, IDirect3DTexture9* compact,
        u32 width, u32 height, u32 levels, u32 block)
    {
        if (!legacy || legacy->GetLevelCount()!=levels) return false;
        for (u32 level=0; level<levels; ++level) {
            if (!same_dds_level(legacy,compact,level,width,height,block)) return false;
            width = width>1 ? width/2 : 1;
            height = height>1 ? height/2 : 1;
        }
        return true;
    }
}

extern "C" void dds_timing::measure_dds(bool active)
{
    texture_measure_thread = active ? GetCurrentThreadId() : 0;
}

extern "C" u64 dds_timing::dds_scope_start()
{
    if (!texture_measure_thread || texture_measure_thread != GetCurrentThreadId()) return 0;
    return capture_texture_tick();
}

extern "C" u64 dds_timing::finish_dds_scope(unsigned stage, u64 start, u32 bytes)
{
    const u64 elapsed = capture_texture_tick()-start;
    texture_measure_totals[stage*3] += elapsed;
    ++texture_measure_totals[stage*3+1];
    texture_measure_totals[stage*3+2] += bytes;
    return elapsed;
}

extern "C" void dds_timing::snapshot_dds(u64 (&out)[Fields])
{
    CopyMemory(out,texture_measure_totals,sizeof(texture_measure_totals));
}
