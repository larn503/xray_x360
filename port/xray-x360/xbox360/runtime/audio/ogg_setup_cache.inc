#include "codec_internal.h"

enum { XR_SETUP_SLOTS=8, XR_SETUP_BYTES=4096, XR_ID_BYTES=30, XR_REOPEN_FULL=1 };

struct xr_setup_session {
    unsigned char id[XR_ID_BYTES];
    int valid_id;
    int compact;
};

struct xr_setup_entry {
    unsigned char id[XR_ID_BYTES];
    unsigned char setup[XR_SETUP_BYTES];
    unsigned char blockflag[64];
    unsigned int bytes;
    int modes;
};

/* This table is only accessed from the main-thread sound inspection path. */
static struct xr_setup_entry xr_setup_entries[XR_SETUP_SLOTS];
static unsigned int xr_setup_next;

unsigned int xr_ogg_setup_storage(void)
{
    return sizeof(xr_setup_entries)+sizeof(xr_setup_next);
}

static int xr_setup_restore(codec_setup_info *setup,const struct xr_setup_entry *entry)
{
    int i;
    for(i=0;i<entry->modes;++i){
        vorbis_info_mode *mode=_ogg_calloc(1,sizeof(*mode));
        if(!mode){
            while(i>0){
                --i;
                _ogg_free(setup->mode_param[i]);
                setup->mode_param[i]=NULL;
            }
            return 0;
        }
        mode->blockflag=entry->blockflag[i];
        setup->mode_param[i]=mode;
    }
    setup->modes=entry->modes;
    return 1;
}

static int xr_setup_parse(struct xr_setup_session *session,vorbis_info *info,vorbis_comment *comment,ogg_packet *packet)
{
    codec_setup_info *setup=info->codec_setup;
    unsigned int i;
    int result;
    if(!session || !session->valid_id || packet->bytes<7 || packet->bytes>XR_SETUP_BYTES ||
       packet->packet[0]!=5 || !setup || !info->rate || !comment->vendor || setup->books || setup->modes)
        return vorbis_synthesis_headerin(info,comment,packet);

    for(i=0;i<XR_SETUP_SLOTS;++i){
        const struct xr_setup_entry *entry=xr_setup_entries+i;
        if(entry->bytes==(unsigned int)packet->bytes && !memcmp(entry->id,session->id,XR_ID_BYTES) &&
           !memcmp(entry->setup,packet->packet,entry->bytes) && xr_setup_restore(setup,entry)){
            session->compact=1;
            xr_ogg_setup_event(xr_ogg_setup_hit);
            return 0;
        }
    }

    xr_ogg_setup_event(xr_ogg_setup_miss);
    result=vorbis_synthesis_headerin(info,comment,packet);
    if(result==0 && setup->modes>0 && setup->modes<=64){
        struct xr_setup_entry *entry=xr_setup_entries+xr_setup_next;
        memcpy(entry->id,session->id,XR_ID_BYTES);
        memcpy(entry->setup,packet->packet,packet->bytes);
        for(i=0;i<(unsigned int)setup->modes;++i)
            entry->blockflag[i]=(unsigned char)setup->mode_param[i]->blockflag;
        entry->modes=setup->modes;
        entry->bytes=(unsigned int)packet->bytes;
        xr_setup_next=(xr_setup_next+1)%XR_SETUP_SLOTS;
    }
    return result;
}
