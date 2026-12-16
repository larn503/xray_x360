#include "../simulation/spawn_phase_rows.inc"
#include "../audio/voice_variant_rows.inc"
#include "../audio/ogg_metadata_rows.inc"
#include "../simulation/spawn-resources.inc"
#include "../render/atp-visual-load.inc"
#include "../render/atp-motion-load.inc"

struct AssetPeak {
    asset_spawn_detail::Frame sample;
    spawn_phases::Frame spawn;
    spawn_resources::Frame resources;
    atp_visual::Frame visual;
    atp_motion::Frame motion;
    voice_variants::Counters variants;
    xr_ogg_sample metadata;
    const char* point;
    u32 frame;
    u64 score;
};

static AssetPeak asset_peaks[2][8];

static void sample_asset_peak(const char* point)
{
    AssetPeak next;
    xr_asset_spawn_detail_take(&next.sample);
    xr_spawn_phase_take(&next.spawn);
    take_spawn_resources(next.resources);
    take_atp_visual(next.visual);
    take_atp_motion(next.motion);
    xr_voice_variants_take(&next.variants);
    xr_ogg_metadata_take(&next.metadata);
    next.point=point;
    next.frame=Device.dwFrame;
    next.score=next.sample.phase[asset_spawn_detail::Factory].ticks+
               next.sample.phase[asset_spawn_detail::Spawn].ticks;
    if (!next.score) return;
    const bool atp=point && !strcmp(point,"bandit_atp");
    AssetPeak* list=asset_peaks[atp ? 1 : 0];
    for (unsigned i=0;i<8;++i) {
        if (next.score<=list[i].score) continue;
        for (unsigned j=7;j>i;--j) list[j]=list[j-1];
        list[i]=next;
        break;
    }
}

static void print_asset_peaks(u64 frequency)
{
    for (unsigned group=0;group<2;++group) {
        for (unsigned i=0;i<8 && asset_peaks[group][i].score;++i) {
            const AssetPeak& peak=asset_peaks[group][i];
            const asset_spawn_detail::PhaseCost* phases=peak.sample.phase;
            const asset_spawn_detail::Open& sound=peak.sample.audio;
            record("CORDON_ASSET_PEAK group=%u index=%u point=%s frame=%u hz=%I64u factory=%I64u factory_calls=%u net_spawn=%I64u net_spawn_calls=%u load_voices=%I64u load_voices_calls=%u visual=%I64u visual_calls=%u files=%u streamed=%u bytes=%I64u total_open=%I64u find_file=%I64u make_reader=%I64u vorbis=%I64u\n",
                group,i,peak.point,peak.frame,frequency,
                phases[asset_spawn_detail::Factory].ticks,phases[asset_spawn_detail::Factory].calls,
                phases[asset_spawn_detail::Spawn].ticks,phases[asset_spawn_detail::Spawn].calls,
                phases[asset_spawn_detail::VoiceCollection].ticks,phases[asset_spawn_detail::VoiceCollection].calls,
                phases[asset_spawn_detail::Visual].ticks,phases[asset_spawn_detail::Visual].calls,
                sound.files,sound.streamed,sound.bytes,sound.ticks,sound.lookup,sound.reader,sound.vorbis);
            print_spawn_phases(peak.spawn,group,i,peak.frame);
            print_spawn_resources(peak.resources,group,i,peak.frame);
            print_atp_visual(peak.visual,group,i,peak.frame);
            print_atp_motion(peak.motion,group,i,peak.frame);
            print_voice_variants(peak.variants,group,i,peak.frame);
            print_ogg_metadata(peak.metadata,group,i,peak.frame);
        }
    }
}
