#pragma once

// LZO1X token preflight only. Output bytes still come from the genuine codec.
// The old 2.02 safe decoder reads some match operands before testing input,
// and accumulates extended lengths in a wrapping 32-bit integer.
inline int xr_lzo1x_preflight(const unsigned char* in,unsigned size,
    unsigned capacity,unsigned* decoded)
{
    const int input_overrun=-4,output_overrun=-5,lookbehind=-6;
    unsigned at=0,produced=0,token=0,offset=0,low=0,high=0;
    unsigned long long length=0;
    if(!in||!decoded)return -1;
    if(!size)return input_overrun;
    token=in[at++];
    if(token>17){
        length=token-17;
        if(length<4)goto match_next;
        if(length>capacity-produced)return output_overrun;
        if(length>=size-at)return input_overrun;
        at+=unsigned(length);produced+=unsigned(length);
        goto first_literal;
    }
    goto top_token;
top:
    if(at>=size)return input_overrun;
    token=in[at++];
top_token:
    if(token>=16)goto match;
    length=token;
    if(!length){
        while(at<size&&in[at]==0){length+=255;++at;}
        if(at>=size)return input_overrun;
        length+=15+in[at++];
    }
    length+=3;
    if(length>0xFFFFFFFFull-1)return input_overrun;
    if(length>capacity-produced)return output_overrun;
    if(length>=size-at)return input_overrun;
    at+=unsigned(length);produced+=unsigned(length);
first_literal:
    if(at>=size)return input_overrun;
    token=in[at++];
    if(token>=16)goto match;
    if(at>=size)return input_overrun;
    offset=1+0x800+(token>>2)+(unsigned(in[at++])<<2);length=3;
    goto copy_match;
match:
    if(token>=64){
        if(at>=size)return input_overrun;
        offset=1+((token>>2)&7)+(unsigned(in[at++])<<3);
        length=(token>>5)+1;
    }else if(token>=32){
        length=token&31;
        if(!length){
            while(at<size&&in[at]==0){length+=255;++at;}
            if(at>=size)return input_overrun;
            length+=31+in[at++];
        }
        if(length>0xFFFFFFFFull-2)return input_overrun;
        if(size-at<2)return input_overrun;
        low=in[at++];high=in[at++];offset=1+(low>>2)+(high<<6);length+=2;
    }else if(token>=16){
        offset=(token&8)<<11;length=token&7;
        if(!length){
            while(at<size&&in[at]==0){length+=255;++at;}
            if(at>=size)return input_overrun;
            length+=7+in[at++];
        }
        if(length>0xFFFFFFFFull-2)return input_overrun;
        if(size-at<2)return input_overrun;
        low=in[at++];high=in[at++];offset+=(low>>2)+(high<<6);
        if(!offset){
            if(length!=1)return -1; // canonical encoder end marker
            if(at!=size)return -8;
            *decoded=produced;return 0;
        }
        offset+=0x4000;length+=2;
    }else{
        if(at>=size)return input_overrun;
        offset=1+(token>>2)+(unsigned(in[at++])<<2);length=2;
    }
copy_match:
    if(!offset||offset>produced)return lookbehind;
    if(length>capacity-produced)return output_overrun;
    produced+=unsigned(length);
    token=in[at-2]&3;
    if(!token)goto top;
    length=token;
match_next:
    if(length>capacity-produced)return output_overrun;
    if(length>=size-at)return input_overrun;
    at+=unsigned(length);produced+=unsigned(length);
    token=in[at++];goto match;
}
