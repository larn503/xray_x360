#ifndef XR_VORBIS_COMMENT_INPUT_H
#define XR_VORBIS_COMMENT_INPUT_H
#include <vorbis/codec.h>

namespace xr_vorbis_comment_input {
struct parameters {float minimum,maximum,volume;u32 game_type;float ai;};
enum status {complete,missing,unknown_version,invalid};
struct result {
    status state;const char* diagnostic;u32 version,bytes;
    result(status s,const char* d,u32 v=0,u32 n=0):state(s),diagnostic(d),version(v),bytes(n){}
};
inline u32 word(const u8* p){return u32(p[0])|(u32(p[1])<<8)|(u32(p[2])<<16)|(u32(p[3])<<24);}
inline float scalar(const u8* p){u32 bits=word(p);float value;memcpy(&value,&bits,4);return value;}
inline bool finite(const u8* p){return (word(p)&0x7f800000)!=0x7f800000;}
inline result read(IReader& input,parameters& value){
    const int position=input.tell(),length=input.length();
    if(position<0||length<position)return result(invalid,"vorbis_comment_reader_position");
    const u32 remaining=u32(length-position);
    if(remaining<4)return result(invalid,"vorbis_comment_bounds");
    const u8* bytes=static_cast<const u8*>(input.pointer());const u32 version=word(bytes);
    if(version!=1&&version!=2&&version!=3){input.advance(4);return result(unknown_version,"vorbis_comment_unknown_version",version,4);}
    const u32 consumed=version==1?16:(version==2?20:24);
    if(remaining<consumed)return result(invalid,"vorbis_comment_bounds",version);
    if(!finite(bytes+4)||!finite(bytes+8)||(version>=2&&!finite(bytes+12))||(version==3&&!finite(bytes+20)))return result(invalid,"vorbis_comment_nonfinite",version);
    parameters parsed=value;parsed.minimum=scalar(bytes+4);parsed.maximum=scalar(bytes+8);
    parsed.volume=version>=2?scalar(bytes+12):1.f;parsed.game_type=word(bytes+(version==1?12:16));
    parsed.ai=version==3?scalar(bytes+20):parsed.maximum;
    if(parsed.maximum<0.1f||parsed.ai<0.1f)return result(invalid,"vorbis_comment_max_distance",version);
    value=parsed;input.advance(consumed);return result(complete,NULL,version,consumed);
}
inline result read_comment(const vorbis_comment* comment,parameters& value){
    if(!comment||comment->comments<0)return result(invalid,"vorbis_comment_descriptor");
    if(!comment->comments)return result(missing,"vorbis_comment_missing");
    if(!comment->user_comments||!comment->comment_lengths||comment->comment_lengths[0]<0)return result(invalid,"vorbis_comment_descriptor");
    const int length=comment->comment_lengths[0];
    if(length<4)return result(invalid,"vorbis_comment_bounds");
    if(!comment->user_comments[0])return result(invalid,"vorbis_comment_descriptor");
    IReader input(comment->user_comments[0],length);return read(input,value);
}
}
#endif
