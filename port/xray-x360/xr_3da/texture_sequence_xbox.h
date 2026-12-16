#pragma once
#ifdef _XBOX
#include "texture_sequence_input.h"
#include "xrRender_R1/r1_texture_dds_xbox.h"

namespace xr_texture_sequence {
struct resources {
    xr_vector<IDirect3DBaseTexture9*> frames;
    unsigned ms,source_bytes;
    bool cycled;
    resources():ms(0),source_bytes(0),cycled(false){}
    ~resources(){for(unsigned i=0;i<frames.size();++i)_RELEASE(frames[i]);}
private:
    resources(const resources&);
    resources& operator=(const resources&);
};
struct reader_owner {
    IReader* value;
    explicit reader_owner(IReader* input):value(input){}
    ~reader_owner(){if(value)FS.r_close(value);}
private:
    reader_owner(const reader_owner&);
    reader_owner& operator=(const reader_owner&);
};
// Real FS/DDS/COM transaction used by CTexture. Failure does not publish frames.
inline bool load(IDirect3DDevice9* device,LPCSTR filename,resources& output,const char*& reason)
{
    if(!device || !filename || !filename[0] || !output.frames.empty() || output.ms || output.source_bytes || output.cycled)
        return fail(reason,"sequence_request");
    const int size=FS.file_length(filename);
    if(size<=0 || size>max_source)return fail(reason,"source_size");
    reader_owner reader(FS.r_open(filename));
    if(!reader.value)return fail(reason,"sequence_open");
    if(reader.value->length()!=unsigned(size))return fail(reason,"sequence_size_changed");
    view input;if(!parse(reader.value->pointer(),reader.value->length(),input,reason))return false;
    resources pending;pending.frames.reserve(input.count);
    // Repeated entries are animation timing. Each slot owns a COM reference,
    // while identical filenames within this load share one immutable DDS.
    xr_map<xr_string, IDirect3DBaseTexture9*> loaded_frames;
    unsigned at=input.frames_at;char name[256];
    for(unsigned i=0;i<input.count;++i){
        if(!next(input,at,name))return fail(reason,"sequence_changed");
        const xr_string key(name);
        xr_map<xr_string, IDirect3DBaseTexture9*>::const_iterator prior = loaded_frames.find(key);
        if (prior != loaded_frames.end()) {
            prior->second->AddRef();
            pending.frames.push_back(prior->second);
            continue;
        }
        u32 bytes=0;IDirect3DBaseTexture9* texture=xr_r1_load_named_dds_xbox(device,name,bytes);
        if(!texture)return fail(reason,"sequence_frame_load");
        if(bytes>max_source_memory-pending.source_bytes){texture->Release();return fail(reason,"sequence_memory");}
        pending.frames.push_back(texture);pending.source_bytes+=bytes;
        loaded_frames[key] = texture;
    }
    output.frames.swap(pending.frames);output.ms=input.ms;output.cycled=input.cycled;output.source_bytes=pending.source_bytes;
    reason="ok";return true;
}
}
#endif
