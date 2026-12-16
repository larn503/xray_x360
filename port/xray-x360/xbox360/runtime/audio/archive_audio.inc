#include "../session/asset_spawn_detail.h"

namespace {
    asset_spawn_detail::Read archive_audio_read;

    u64 archive_audio_clock()
    {
        LARGE_INTEGER tick;
        QueryPerformanceCounter(&tick);
        return tick.QuadPart;
    }

    bool seek_read_from_open_archive(HANDLE file,u32 archive_size,u32 offset,u32 size,u8* bytes)
    {
        if (!file || file==INVALID_HANDLE_VALUE || offset>archive_size || size>archive_size-offset || !size || !bytes)
            return false;
        DWORD high = 0;
        const DWORD length = GetFileSize(file,&high);
        if (high || length==INVALID_FILE_SIZE || length!=archive_size)
            return false;
        LONG seek_high = 0;
        if (SetFilePointer(file,offset,&seek_high,FILE_BEGIN)!=offset || seek_high)
            return false;
        DWORD read = 0;
        return ReadFile(file,bytes,size,&read,0) && read==size;
    }

    bool archive_audio_member(const char* name,u32 size)
    {
        if (!size || size>=256u*1024u || GetCurrentThreadId()!=xr_archive_audio_thread)
            return false;
        const char* suffix = strext(name);
        return suffix && !_stricmp(suffix,".ogg");
    }

    bool read_counted_archive_member(asset_spawn_detail::Read& stats, unsigned mode, HANDLE archive,const char* path,u32 archive_size,u32 offset,u32 size,u32 limit,u8* output,const char** error)
    {
        const u64 start = archive_audio_clock();
        ++stats.calls;
        stats.bytes+=size;
        bool read=false;
        if (mode) {
            read=seek_read_from_open_archive(archive,archive_size,offset,size,output);
            if (read) ++stats.borrowed;
            else ++stats.fallback;
        }
        if (mode==2 && read) {
            u8* check=xr_alloc<u8>(size);
            const bool same=check && xr_read_archive_file_region(path,archive_size,offset,size,limit,check,error) &&
                            memcmp(output,check,size)==0;
            xr_free(check);
            ++stats.checked;
            if (!same) {
                ++stats.different;
                read=false;
            }
        }
        if (!read) read=xr_read_archive_file_region(path,archive_size,offset,size,limit,output,error);
        else if (error) *error=0;
        stats.ticks+=archive_audio_clock()-start;
        return read;
    }

    bool read_audio_member(HANDLE archive,const char* path,u32 archive_size,u32 offset,u32 size,u32 limit,u8* output,const char** error)
    {
        return read_counted_archive_member(archive_audio_read,xr_archive_audio_mode,
            archive,path,archive_size,offset,size,limit,output,error);
    }
}

extern "C" void xr_archive_audio_detail(asset_spawn_detail::Read* out)
{
    *out=archive_audio_read;
}
