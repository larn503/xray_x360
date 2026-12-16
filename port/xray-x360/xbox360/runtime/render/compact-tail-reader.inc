// The compact DDS path reads a 128-byte header followed by one resident mip range.
// Keep a private archive handle and bypass the stream's eager 64 KiB first window.
extern "C" bool xr_copy_dds_archive_job(const CLocatorAPI* locator, const CLocatorAPI::file& member,
    char* path, u32 capacity, u32& archive_bytes);

namespace compact_tail {
    u64 totals[Count];
    unsigned mode;

    class ArchiveReader {
        HANDLE handle;
        u32 start, size;
        ArchiveReader(const ArchiveReader&);
        ArchiveReader& operator=(const ArchiveReader&);
    public:
        ArchiveReader() : handle(INVALID_HANDLE_VALUE), start(0), size(0) {}
        ~ArchiveReader() { close(); }

        bool open(LPCSTR path)
        {
            if (FS.m_Flags.test(CLocatorAPI::flBuildCopy | CLocatorAPI::flEBuildCopy |
                CLocatorAPI::flCacheFiles | CLocatorAPI::flDumpFileActivity)) return false;
            const CLocatorAPI::file* member = FS.exist(path);
            if (!member || member->size_real < 128u*1024u || member->size_real > 0x7fffffffu) return false;
            string_path archive;
            u32 archive_bytes;
            if (!xr_copy_dds_archive_job(&FS,*member,archive,sizeof(archive),archive_bytes)) return false;
            handle = CreateFileA(archive,GENERIC_READ,FILE_SHARE_READ | FILE_SHARE_WRITE,
                0,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,0);
            if (!active()) return false;
            DWORD high = 0;
            const DWORD length = GetFileSize(handle,&high);
            if (high || length == INVALID_FILE_SIZE || length != archive_bytes) {
                close();
                return false;
            }
            start = member->ptr;
            size = member->size_real;
            ++totals[Opened];
            return true;
        }

        bool active() const { return handle != INVALID_HANDLE_VALUE; }
        u32 length() const { return size; }

        bool read(u32 offset, void* output, u32 bytes) const
        {
            if (!active() || offset > size || bytes > size-offset) return false;
            LONG high = 0;
            if (SetFilePointer(handle,start+offset,&high,FILE_BEGIN) != start+offset || high)
                return false;
            DWORD count = 0;
            const bool ok = ReadFile(handle,output,bytes,&count,NULL) != 0;
            totals[Bytes] += count;
            return ok && count == bytes;
        }

        void close()
        {
            if (!active()) return;
            CloseHandle(handle);
            handle = INVALID_HANDLE_VALUE;
        }
    };

    bool matches_stock(LPCSTR path, const u8* header, u32 length, u32 offset, const void* data, u32 bytes)
    {
        CStreamReader* stock = FS.rs_open(NULL,path);
        if (!stock) return false;
        bool same = stock->length() == length;
        if (same) {
            u8 compare[1024];
            stock->r(compare,128);
            same = memcmp(compare,header,128) == 0;
            stock->seek(offset);
            for (u32 position=0; same && position<bytes;) {
                const u32 count = _min(u32(sizeof(compare)),bytes-position);
                stock->r(compare,count);
                same = memcmp(compare,static_cast<const u8*>(data)+position,count) == 0;
                position += count;
            }
        }
        FS.r_close(stock);
        return same;
    }
}

extern "C" void xr_compact_tail_config(unsigned mode)
{
    compact_tail::mode = mode;
}

extern "C" void xr_compact_tail_snapshot(u64 (&out)[compact_tail::Count])
{
    CopyMemory(out,compact_tail::totals,sizeof(out));
}
