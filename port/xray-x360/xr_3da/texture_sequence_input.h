#pragma once
#include <string.h>

namespace xr_texture_sequence {
enum { max_source=65536, max_frames=256, max_line=255, max_source_memory=0x0FFFFFFF };
typedef char require_unsigned32[(sizeof(unsigned)==4)?1:-1];
struct view {
    const unsigned char* data;
    unsigned size,frames_at,count,ms,fps;
    bool cycled;
    view():data(NULL),size(0),frames_at(0),count(0),ms(0),fps(0),cycled(false){}
};
typedef char require_small_view[(sizeof(view)<=64)?1:-1];
inline bool fail(const char*& reason,const char* value){reason=value;return false;}
inline bool whitespace(unsigned char c){return c==' ' || c=='\t' || c=='\v' || c=='\f';}
inline bool line(const unsigned char* data,unsigned size,unsigned& at,unsigned& begin,unsigned& length)
{
    if(at>=size)return false;
    begin=at;
    while(at<size && data[at]!='\r' && data[at]!='\n')++at;
    length=at-begin;
    if(at<size){const unsigned char first=data[at++];if(at<size && ((first=='\r' && data[at]=='\n') || (first=='\n' && data[at]=='\r')))++at;}
    return true;
}
inline void trim(const unsigned char* data,unsigned& begin,unsigned& length)
{
    while(length && whitespace(data[begin])){++begin;--length;}
    while(length && whitespace(data[begin+length-1]))--length;
}
inline bool cycled_word(const unsigned char* data,unsigned begin,unsigned length)
{
    if(length!=6)return false;
    const char* word="cycled";
    for(unsigned i=0;i<6;++i){unsigned char c=data[begin+i];if(c>='A' && c<='Z')c+=32;if(c!=word[i])return false;}
    return true;
}
inline bool path(const unsigned char* data,unsigned begin,unsigned length)
{
    if(!length || length>max_line || data[begin]=='/' || data[begin]=='\\')return false;
    unsigned segment=0;
    for(unsigned i=0;i<=length;++i){
        const unsigned char c=i<length?data[begin+i]:'/';
        if(c=='/' || c=='\\'){
            const unsigned n=i-segment;
            if(!n || (n==1 && data[begin+segment]=='.') ||
                (n==2 && data[begin+segment]=='.' && data[begin+segment+1]=='.'))return false;
            segment=i+1;
        }else if(c<32 || c==127 || c==':' || c=='"' || c=='<' || c=='>' || c=='|' || c=='?' || c=='*')return false;
    }
    return true;
}
inline bool parse(const void* source,unsigned size,view& output,const char*& reason)
{
    if(!source)return fail(reason,"null_data");
    if(!size || size>max_source)return fail(reason,"source_size");
    const unsigned char* data=static_cast<const unsigned char*>(source);
    if(memchr(data,0,size))return fail(reason,"embedded_nul");
    unsigned at=0,begin=0,length=0;view result;result.data=data;result.size=size;
    if(!line(data,size,at,begin,length) || length>max_line)return fail(reason,"line_size");
    trim(data,begin,length);
    if(cycled_word(data,begin,length)){
        result.cycled=true;
        if(!line(data,size,at,begin,length))return fail(reason,"missing_rate");
        if(length>max_line)return fail(reason,"line_size");
        trim(data,begin,length);
    }
    if(!length)return fail(reason,"rate_syntax");
    unsigned fps=0;
    for(unsigned i=0;i<length;++i){
        const unsigned char c=data[begin+i];if(c<'0' || c>'9')return fail(reason,"rate_syntax");
        const unsigned digit=c-'0';if(fps>(1000-digit)/10)return fail(reason,"rate_range");fps=fps*10+digit;
    }
    if(!fps || fps>1000)return fail(reason,"rate_range");
    result.fps=fps;result.ms=1000/fps;result.frames_at=at;
    while(line(data,size,at,begin,length)){
        if(length>max_line)return fail(reason,"line_size");
        trim(data,begin,length);if(!length)continue;
        if(!path(data,begin,length))return fail(reason,"frame_path");
        if(result.count==max_frames)return fail(reason,"frame_count");++result.count;
    }
    if(!result.count)return fail(reason,"frame_count");
    output=result;reason="ok";return true;
}
inline bool next(const view& input,unsigned& at,char (&output)[256])
{
    if(!input.data || input.size>max_source || at>input.size)return false;
    unsigned cursor=at,begin=0,length=0;
    while(line(input.data,input.size,cursor,begin,length)){
        if(length>max_line)return false;trim(input.data,begin,length);if(!length)continue;
        if(!path(input.data,begin,length))return false;
        memcpy(output,input.data+begin,length);output[length]=0;at=cursor;return true;
    }
    return false;
}
inline bool frame(unsigned time,unsigned ms,unsigned count,bool cycled,unsigned& output)
{
    if(!ms || !count || count>max_frames)return false;
    const unsigned tick=time/ms;
    unsigned index=tick%(cycled?count*2:count);
    if(cycled && index>=count)index=(count-1)-(index%count);
    output=index;return true;
}
}
