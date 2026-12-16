#ifndef XR_VORBIS_INPUT_H
#define XR_VORBIS_INPUT_H
#include <vorbis/vorbisfile.h>

// The sound source owns its actual IReader; codec close never deletes it.
namespace xr_vorbis_input {
template<class Reader> inline size_t read_from(void* output,size_t size,size_t count,void* source){
    if(!source||!size||!count)return 0;
    Reader* input=static_cast<Reader*>(source);
    const int position=input->tell(),length=input->length();
    if(position<0||length<position)return 0;
    const size_t available=size_t(length-position)/size;
    const size_t blocks=count<available?count:available;
    if(!blocks||!output)return 0;
    input->r(output,int(blocks*size));
    return blocks;
}
template<class Reader> inline int seek_in(void* source,ogg_int64_t offset,int origin){
    if(!source)return -1;
    Reader* input=static_cast<Reader*>(source);
    const ogg_int64_t length=input->length(),position=input->tell();
    if(length<0||position<0||position>length)return -1;
    ogg_int64_t base;
    if(origin==SEEK_SET)base=0;
    else if(origin==SEEK_CUR)base=position;
    else if(origin==SEEK_END)base=length;
    else return -1;
    if(offset< -base||offset>length-base)return -1;
    input->seek(int(base+offset));
    return 0;
}
inline size_t read(void* output,size_t size,size_t count,void* source){
    return read_from<IReader>(output,size,count,source);
}
inline int seek(void* source,ogg_int64_t offset,int origin){
    return seek_in<IReader>(source,offset,origin);
}
inline int close(void*){return 0;}
inline long tell(void* source){return source?static_cast<IReader*>(source)->tell():-1;}
inline ov_callbacks callbacks(){
    ov_callbacks value={read,seek,close,tell};return value;
}
}
#endif
