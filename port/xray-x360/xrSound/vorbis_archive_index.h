#pragma once
#include <stdlib.h>
#include <vorbis/vorbisfile.h>

namespace xr_vorbis_archive {
// A mounted archive record identifies immutable bytes. Loose overrides and entries
// without a content checksum always go through the ordinary Vorbis open.
struct Entry {
    unsigned archive, offset, crc, bytes;
    bool matches(const Entry& b) const {
        return archive==b.archive && offset==b.offset && crc==b.crc && bytes==b.bytes;
    }
};

struct Index {
    ogg_int64_t lastPage, headers, firstPcm, frames;
    long serial;
};

struct Slot { Entry key; Index index; };
struct Cache {
    volatile LONG busy;
    unsigned next;
    Slot slots[8];
};
inline Cache& cache() {
    static Cache shared = {};
    return shared;
}

// All readers get private copies. Contention costs an ordinary open. The
// lock covers only fixed-size records and never spans I/O or codec work.
inline bool find(const Entry& key, Index& index) {
    Cache& c=cache();
    if(InterlockedCompareExchange(&c.busy,1,0))return false;
    bool found=false;
    for(unsigned i=0;i<8;i++){
        if(c.slots[i].key.matches(key)){
            index=c.slots[i].index;
            found=true;
            break;
        }
    }
    InterlockedExchange(&c.busy,0);
    return found;
}

inline void remember(const Entry& key, const Index& index) {
    Cache& c=cache();
    if(InterlockedCompareExchange(&c.busy,1,0))return;
    unsigned slot=0;
    while(slot<8 && !c.slots[slot].key.matches(key))++slot;
    if(slot==8){
        slot=c.next;
        c.next=(slot+1)%8;
    }
    c.slots[slot].key=key;
    c.slots[slot].index=index;
    InterlockedExchange(&c.busy,0);
}

inline int open(void* reader,OggVorbis_File* file,ov_callbacks callbacks,
                const Entry& key,bool* reused=NULL) {
    if(reused)*reused=false;
    if(key.archive==~0u || !key.crc || !key.bytes)
        return ov_open_callbacks(reader,file,NULL,0,callbacks);

    int status=ov_test_callbacks(reader,file,NULL,0,callbacks);
    if(status)return status;
    // At PARTOPEN the second serialnos element contains the BOS count. It
    // has a different layout after ov_test_open, so check it only here.
    const bool singleBos=file->seekable && file->serialnos[1]==1;
    Index index;
    if(singleBos && find(key,index) && index.serial==file->os.serialno &&
       index.headers==file->dataoffsets[0]){
        ogg_int64_t* offsets=(ogg_int64_t*)_ogg_malloc(2*sizeof(*offsets));
        ogg_int64_t* pcm=(ogg_int64_t*)_ogg_malloc(2*sizeof(*pcm));
        if(offsets && pcm){
            // Mirrors the single-link result of libvorbisfile 1.3.7's
            // _open_seekable2. offsets[1] is the last page, not the file size.
            offsets[0]=0;offsets[1]=index.lastPage;
            pcm[0]=index.firstPcm;pcm[1]=index.frames;
            _ogg_free(file->offsets);
            file->offsets=offsets;file->pcmlengths=pcm;
            file->end=key.bytes;file->ready_state=OPENED;
            status=ov_raw_seek(file,index.headers);
            if(!status){
                if(reused)*reused=true;
                return 0;
            }
            // Ownership on failed open matches libvorbisfile. Retry from
            // the start with a fresh parser if the reader allows it.
            file->datasource=NULL;
            ov_clear(file);
            if(callbacks.seek_func(reader,0,SEEK_SET))return status;
            return ov_open_callbacks(reader,file,NULL,0,callbacks);
        }
        _ogg_free(offsets);
        _ogg_free(pcm);
    }
    status=ov_test_open(file);
    if(!status && singleBos && file->links==1 && file->end==key.bytes &&
       file->offsets[0]==0 && file->dataoffsets[0]>=0 &&
       file->offsets[1]>=file->dataoffsets[0] && file->offsets[1]<file->end &&
       file->pcmlengths[0]>=0 && file->pcmlengths[1]>0){
        index.lastPage=file->offsets[1];index.headers=file->dataoffsets[0];
        index.firstPcm=file->pcmlengths[0];index.frames=file->pcmlengths[1];
        index.serial=file->serialnos[0];
        remember(key,index);
    }
    return status;
}
}
