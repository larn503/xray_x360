#pragma once
#ifdef _XBOX
#include "vorbis_input.h"
#include "../xbox360/runtime/session/asset_spawn_detail.h"
#include "../xrCore/stream_reader.h"
#include "../xrCore/xr_loose_reader_policy.h"

int xr_open_resident_sound(IReader* resident,OggVorbis_File& codec,bool inspect,bool from_archive);

// Vorbis borrows its datasource until ov_clear. Both source inspection and
// live playback resolve the original file through the engine filesystem.
class xr_sound_wave {
    IReader* resident;
    CStreamReader* stream;
    xr_sound_wave(const xr_sound_wave&);
    xr_sound_wave& operator=(const xr_sound_wave&);

    static long stream_tell(void* data) {
        return data ? static_cast<CStreamReader*>(data)->tell() : -1;
    }
    static u64 stamp(const asset_spawn_detail::Open* profile) {
        if (!profile) return 0;
        LARGE_INTEGER value;
        QueryPerformanceCounter(&value);
        return value.QuadPart;
    }
public:
    xr_sound_wave():resident(NULL),stream(NULL) {}
    ~xr_sound_wave() {
        if (stream) FS.r_close(stream);
        if (resident) FS.r_close(resident);
    }
    bool open(LPCSTR name, OggVorbis_File& codec, LPCSTR stage, asset_spawn_detail::Open* profile=0) {
        const u64 start=stamp(profile);
        const CLocatorAPI::file* entry=FS.exist(name);
        const u64 located=stamp(profile);
        if (!entry || !entry->size_real || entry->size_real>XrLooseReaderPolicy::limit(name))
            return false;
        if (profile) {
            profile->files=1;
            profile->lookup=located-start;
            profile->bytes=entry->size_real;
        }
        if (entry->size_real>=256u*1024u) {
            stream=FS.rs_open(NULL,name);
            const u64 ready=stamp(profile);
            if (!stream) return false;
            const ov_callbacks cb={xr_vorbis_input::read_from<CStreamReader>,
                xr_vorbis_input::seek_in<CStreamReader>,xr_vorbis_input::close,stream_tell};
            const int status=ov_open_callbacks(stream,&codec,NULL,0,cb);
            if (profile) {
                profile->streamed=1;
                profile->reader=ready-located;
                profile->vorbis=stamp(profile)-ready;
            }
            Msg("XBOX_OGG_STREAM stage=%s name=%s bytes=%u window=65536 codec=%d",
                stage,name,entry->size_real,status);
            return status==0;
        }
        const bool from_archive=entry->vfs!=u32(-1);
        resident=FS.r_open(name);
        const u64 ready=stamp(profile);
        const bool opened=resident && resident->length()>0 &&
            xr_open_resident_sound(resident,codec,profile!=NULL,from_archive)==0;
        if (profile) {
            profile->reader=ready-located;
            profile->vorbis=stamp(profile)-ready;
        }
        return opened;
    }
};
#endif
