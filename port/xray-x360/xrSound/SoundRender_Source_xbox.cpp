#include "stdafx.h"
#include "SoundRender_Core.h"
#include "SoundRender_Source.h"
#include "sound_wave_xbox.h"
#include "vorbis_comment_input.h"

#ifdef _XBOX
#include "../xbox360/runtime/audio/sound_source_trace.inc"
#include "../xbox360/runtime/session/asset_spawn_detail.inc"
#include "../xbox360/runtime/audio/ogg_metadata_profile.inc"
#include "../xbox360/runtime/audio/ogg_metadata_reader.inc"

void CSoundRender_Source::LoadWave(LPCSTR name)
{
    SoundSourceTrace trace(name);
    pname=name;
    xr_sound_wave input;
    OggVorbis_File codec;
    asset_spawn_detail::Open open_sample={};
    const u64 open_start=xr_asset_spawn_detail_begin();
    R_ASSERT3(input.open(name,codec,"source",open_start ? &open_sample : 0),"sound_native_source_open",name);
    if (open_start) {
        open_sample.ticks=asset_spawn_clock()-open_start;
        collect_wave_time(open_sample);
    }
    trace.open_done();
    vorbis_info* info=ov_info(&codec,-1);
    R_ASSERT3(info && info->channels==1 && info->rate==44100 && ov_streams(&codec)==1,
        "sound_native_source_format",name);
    R_ASSERT3(psSoundFreq==sf_44K && SoundRender->wfm.nSamplesPerSec==44100,
        "sound_native_22k_not_supported",name);
    const ogg_int64_t frames=ov_pcm_total(&codec,-1);
    R_ASSERT3(frames>0 && frames<=ogg_int64_t(u32(-1)/2),"sound_native_source_pcm_size",name);
    const u64 bytes=u64(frames)*2;
    const u64 duration=bytes*1000/88200+sdef_source_footer;
    R_ASSERT3(duration>0 && duration<=u32(-1),"sound_native_source_duration",name);
    xr_vorbis_comment_input::parameters parameters={m_fMinDist,m_fMaxDist,m_fBaseVolume,m_uGameType,m_fMaxAIDist};
    const xr_vorbis_comment_input::result parsed=xr_vorbis_comment_input::read_comment(ov_comment(&codec,-1),parameters);
    R_ASSERT3(parsed.state!=xr_vorbis_comment_input::invalid,parsed.diagnostic,name);
    if(parsed.state!=xr_vorbis_comment_input::complete)
        Msg("! sound: %s: %s",parsed.diagnostic,name);
    m_fMinDist=parameters.minimum;m_fMaxDist=parameters.maximum;
    m_fBaseVolume=parameters.volume;m_uGameType=parameters.game_type;m_fMaxAIDist=parameters.ai;
    dwBytesTotal=u32(bytes);dwBytesPerMS=88200/1000;dwTimeTotal=u32(duration);
    R_ASSERT3(ov_clear(&codec)==0,"sound_native_source_codec_clear",name);
}

#include "../xbox360/runtime/session/pcm_sample.h"

void CSoundRender_Source::decompress(u32 line,OggVorbis_File* codec)
{
    R_ASSERT2(codec,"sound_native_cache_codec");
    const u32 size=SoundRender->cache.get_linesize();
    const u64 offset=u64(line)*size;
    R_ASSERT3(!(size&1) && offset<dwBytesTotal,"sound_native_cache_line_bounds",*pname);
    const u32 count=_min(u32(dwBytesTotal-offset),size);
    char* output=static_cast<char*>(SoundRender->cache.get_dataptr(CAT,line));
    const ogg_int64_t current=ov_pcm_tell(codec);
    R_ASSERT3(current>=0,"sound_native_cache_tell",*pname);
    if(current!=ogg_int64_t(offset/2))
        R_ASSERT3(ov_pcm_seek(codec,ogg_int64_t(offset/2))==0,"sound_native_cache_seek",*pname);
    i_decompress_fr(codec,output,count);
    // Only bytes beyond the declared, verified PCM end are padding.
    if(count<size)Memory.mem_fill(output+count,0,size-count);
}

void CSoundRender_Source::i_decompress_fr(OggVorbis_File* codec,char* output,u32 bytes)
{
    R_ASSERT3(!(bytes&1),"sound_native_decode_alignment",*pname);
    short* destination=reinterpret_cast<short*>(output);
    u32 remaining=bytes/2;
    while(remaining){
        float** pcm=NULL;int section=-1;
        const long count=ov_read_float(codec,&pcm,int(_min(remaining,u32(4096))),&section);
        R_ASSERT3(count>0 && u32(count)<=remaining && section==0 && pcm && pcm[0],
            "sound_native_decode_error_or_early_eof",*pname);
        for(long i=0;i<count;++i){
            u32 sample_bits;
            memcpy(&sample_bits,pcm[0]+i,sizeof(sample_bits));
            if(xr_pcm_normal_sample(sample_bits,*destination)){
                ++destination;
                continue;
            }
            R_ASSERT3(_valid(pcm[0][i]),"sound_native_decode_nonfinite",*pname);
            // Bound before integer conversion, preserving the original floor/clamp.
            const float value=pcm[0][i];
            u32 bits;memcpy(&bits,&value,sizeof(bits));
            // Legacy x86 iFloor maps negative zero to -1. Preserve that original
            // PCM quirk, while avoiding its undefined shift counts on PowerPC.
            const int sample=value>=1.f?32767:(value<=-1.f?-32768:
                (bits==0x80000000u?-1:int(floorf(value*32768.f))));
            *destination++=short(sample);
        }
        remaining-=u32(count);
    }
}

void CSoundRender_Source::i_decompress_hr(OggVorbis_File*,char*,u32)
{
    FATAL("sound_native_22k_not_supported");
}
#endif
