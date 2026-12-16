#include "ogg_metadata.h"

extern "C" int xr_ov_open_metadata(void* source,OggVorbis_File* file,ov_callbacks callbacks);

namespace {
    class OggInspectionScope {
    public:
        explicit OggInspectionScope(bool tracked):active_(tracked) {
            if (!tracked) return;
            ogg_inspection_active=true;
            ogg_profile_count(&xr_ogg_sample::inspection_calls);
        }
        ~OggInspectionScope() { if (active_) ogg_inspection_active=false; }
    private:
        bool active_;
    };

    bool same_comments(OggVorbis_File& candidate,OggVorbis_File& stock)
    {
        const vorbis_comment* a=ov_comment(&candidate,-1);
        const vorbis_comment* b=ov_comment(&stock,-1);
        if (!a || !b || a->comments!=b->comments) return false;
        if ((a->vendor==NULL)!=(b->vendor==NULL)) return false;
        if (a->vendor && strcmp(a->vendor,b->vendor)) return false;
        for (int i=0;i<a->comments;++i) {
            const int length=a->comment_lengths[i];
            if (length!=b->comment_lengths[i] || length<0) return false;
            if ((a->user_comments[i]==NULL)!=(b->user_comments[i]==NULL)) return false;
            if (length && (!a->user_comments[i] || memcmp(a->user_comments[i],b->user_comments[i],length)))
                return false;
        }
        return true;
    }

    bool same_source_metadata(OggVorbis_File& candidate,OggVorbis_File& stock)
    {
        const vorbis_info* a=ov_info(&candidate,-1);
        const vorbis_info* b=ov_info(&stock,-1);
        return a && b && a->channels==b->channels && a->rate==b->rate &&
            ov_streams(&candidate)==ov_streams(&stock) && ov_pcm_total(&candidate,-1)==ov_pcm_total(&stock,-1) &&
            same_comments(candidate,stock);
    }
}

int xr_open_resident_sound(IReader* resident,OggVorbis_File& codec,bool inspect,bool from_archive)
{
    const bool tracked=inspect && xr_asset_spawn_detail_begin()!=0;
    OggInspectionScope scope(tracked);
    const ov_callbacks callbacks=xr_vorbis_input::callbacks();
    if (!tracked || !from_archive) return ov_open_callbacks(resident,&codec,NULL,0,callbacks);
    ogg_profile_count(&xr_ogg_sample::eligible);
    if (!xr_ogg_metadata_mode) return ov_open_callbacks(resident,&codec,NULL,0,callbacks);

    const int candidate=xr_ov_open_metadata(resident,&codec,callbacks);
    if (xr_ogg_metadata_mode==2) {
        OggVorbis_File reference;
        resident->seek(0);
        ogg_inspection_active=false;
        const int stock=ov_open_callbacks(resident,&reference,NULL,0,callbacks);
        const bool same=candidate==stock && (stock || same_source_metadata(codec,reference));
        if (!stock) ov_clear(&reference);
        ogg_profile_count(&xr_ogg_sample::checked);
        if (!same) {
            ogg_profile_count(&xr_ogg_sample::different);
            if (!candidate) ov_clear(&codec);
            resident->seek(0);
            return ov_open_callbacks(resident,&codec,NULL,0,callbacks);
        }
    }
    if (!candidate) return 0;
    ogg_profile_count(&xr_ogg_sample::fallback);
    resident->seek(0);
    return ov_open_callbacks(resident,&codec,NULL,0,callbacks);
}
