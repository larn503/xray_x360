namespace {
    asset_spawn_detail::Read archive_dds_read;

    bool archive_dds_member(const char* name, u32 size)
    {
        if (!xr_archive_dds_mode || !size || size >= 256u*1024u ||
            GetCurrentThreadId() != xr_archive_audio_thread)
            return false;
        const char* suffix = strext(name);
        return suffix && !_stricmp(suffix, ".dds");
    }

    bool read_dds_member(HANDLE archive, const char* path, u32 archive_size,
        u32 offset, u32 size, u32 limit, u8* output, const char** error)
    {
        return read_counted_archive_member(archive_dds_read, xr_archive_dds_mode - 1,
            archive, path, archive_size, offset, size, limit, output, error);
    }
}

extern "C" void xr_archive_dds_detail(asset_spawn_detail::Read* out)
{
    *out = archive_dds_read;
}
