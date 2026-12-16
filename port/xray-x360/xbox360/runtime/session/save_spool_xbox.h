#pragma once

#ifdef _XBOX
#include "rt_compressor_checked_xbox.h"

namespace xbox_save_spool {

enum { block_size=8192, max_size=0x7fffffffu };

class temporary_file {
    LPCSTR name;
    HANDLE file;
    bool created;

    temporary_file(const temporary_file&);
    temporary_file& operator=(const temporary_file&);
public:
    explicit temporary_file(LPCSTR path):name(path),created(false)
    {
        file=CreateFileA(path,GENERIC_READ|GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
        created=file!=INVALID_HANDLE_VALUE;
    }
    ~temporary_file()
    {
        discard();
    }
    bool valid() const { return file!=INVALID_HANDLE_VALUE; }
    bool length(u32& bytes) const
    {
        if (!valid()) return false;
        DWORD high=0;
        const DWORD low=GetFileSize(file,&high);
        if (high || low==INVALID_FILE_SIZE || !low) return false;
        bytes=low;
        return true;
    }
    void discard()
    {
        if (valid()) {
            CloseHandle(file);
            file=INVALID_HANDLE_VALUE;
        }
        if (created && DeleteFileA(name)) created=false;
    }
    bool seek(u32 position)
    {
        return valid() && position<=max_size && SetFilePointer(file,LONG(position),NULL,FILE_BEGIN)==position;
    }
    bool write(const void* data,u32 size)
    {
        DWORD written=0;
        return valid() && WriteFile(file,data,size,&written,NULL) && written==size;
    }
    bool read(void* data,u32 size)
    {
        DWORD read=0;
        return valid() && ReadFile(file,data,size,&read,NULL) && read==size;
    }
    bool publish(LPCSTR destination)
    {
        if (!valid() || !FlushFileBuffers(file)) return false;
        const bool closed=!!CloseHandle(file);
        file=INVALID_HANDLE_VALUE;
        if (!closed || !MoveFileExA(name,destination,MOVEFILE_REPLACE_EXISTING)) return false;
        created=false;
        return true;
    }
};

class writer : public IWriter {
    temporary_file& file;
    u8 buffer[block_size];
    u32 start, used, position;
    bool okay;
public:
    explicit writer(temporary_file& output,u32 offset=0):
        file(output),start(offset),used(0),position(offset),okay(output.valid()) {}
    virtual bool valid() { return okay; }
    virtual u32 tell() { return position; }
    bool flush()
    {
        if (!okay) return false;
        if (used) okay=file.seek(start) && file.write(buffer,used);
        start=position;
        used=0;
        return okay;
    }
    virtual void seek(u32 target)
    {
        if (target<start || target-start>used) {
            flush();
            start=target;
        }
        position=target;
    }
    virtual void w(const void* data,u32 count)
    {
        if (position>max_size || count>max_size-position) okay=false;
        const u8* bytes=static_cast<const u8*>(data);
        while (okay && count) {
            const u32 offset=position-start;
            if (offset==block_size) { flush(); continue; }
            const u32 part=_min(count,u32(block_size)-offset);
            memcpy(buffer+offset,bytes,part);
            position+=part;
            used=_max(used,position-start);
            bytes+=part;
            count-=part;
        }
    }
};

inline u32 available()
{
    MEMORYSTATUS memory={sizeof(memory)};
    GlobalMemoryStatus(&memory);
    return memory.dwAvailPhys;
}

inline bool write_literal(temporary_file& source,temporary_file& destination,u32 size,u32 offset)
{
    if (!size || !source.seek(0)) return false;
    writer output(destination,offset);
    // A standard LZO1X initial literal run and end marker. No codec or
    // save-header change is required on the reading side.
    if (size<=238) output.w_u8(u8(size+17));
    else {
        output.w_u8(0);
        u32 remaining=size-18;
        while (remaining>255) { output.w_u8(0); remaining-=255; }
        output.w_u8(u8(remaining));
    }
    u8 bytes[block_size];
    while (output.valid() && size) {
        const u32 part=_min(size,u32(sizeof(bytes)));
        if (!source.read(bytes,part)) return false;
        output.w(bytes,part);
        size-=part;
    }
    const u8 end[]={17,0,0};
    output.w(end,sizeof(end));
    return output.flush();
}

inline bool encode(temporary_file& raw,temporary_file& output,u32 source_size,u32 version)
{
    if (!raw.valid() || !output.valid() || !source_size) return false;
    const u32 header[]={u32(-1),version,source_size};
    if (!output.write(header,sizeof(header))) return false;

    const xr_rtc_result bound=xr_rtc_bound_checked_xbox(source_size);
    const u32 free=available();
    const bool force_literal=strstr(Core.Params,"-xbox_save_literal_probe")!=NULL;
    const u32 reserve=16u*1024*1024;
    const bool room=!bound.error && u64(source_size)+bound.written+reserve<=free;
    if (!force_literal && room) {
        u8* source=static_cast<u8*>(xr_malloc(source_size));
        u8* compressed=source?static_cast<u8*>(xr_malloc(bound.written)):NULL;
        xr_rtc_result result(xr_rtc_null);
        if (source && compressed && raw.seek(0) && raw.read(source,source_size))
            result=xr_rtc_compress_checked_xbox(compressed,bound.written,source,source_size);
        if (source) xr_free(source);
        if (!result.error) {
            const bool written=output.write(compressed,result.written);
            xr_free(compressed);
            Msg("XBOX_SAVE_CODEC mode=lzo raw=%u stored=%u free=%u written=%u",
                source_size,result.written,free,unsigned(written));
            return written;
        }
        if (compressed) xr_free(compressed);
        Msg("XBOX_SAVE_COMPRESS_FALLBACK error=%u raw=%u bound=%u free=%u",
            result.error,source_size,bound.written,free);
    }
    const bool written=write_literal(raw,output,source_size,sizeof(header));
    Msg("XBOX_SAVE_CODEC mode=literal raw=%u free=%u written=%u",
        source_size,free,unsigned(written));
    return written;
}
}
#endif
