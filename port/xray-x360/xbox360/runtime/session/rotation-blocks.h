// The directory stores word offsets. Its high bit marks a block of raw CKeyQR.
// Block boundaries and shared-pool payloads stay eight-byte aligned.
namespace rotation_blocks {
enum { block_keys=32, directory_header=3 };
static const u32 flag=0x80000000u;

struct Range {
    int lo[4],hi[4];
    u32 offsets[4],widths,stride,words;
    void measure(const CKeyQR* keys,u32 count) {
        const int first[]={keys[0].x,keys[0].y,keys[0].z,keys[0].w};
        for(u32 j=0;j<4;++j) lo[j]=hi[j]=first[j];
        for(u32 i=1;i<count;++i) {
            const int v[]={keys[i].x,keys[i].y,keys[i].z,keys[i].w};
            for(u32 j=0;j<4;++j) { lo[j]=_min(lo[j],v[j]);hi[j]=_max(hi[j],v[j]); }
        }
        widths=stride=0;
        for(u32 j=0;j<4;++j) {
            u32 bits=0;
            for(u32 d=hi[j]-lo[j];d;d>>=1) ++bits;
            offsets[j]=stride;
            widths|=bits<<(5*j);
            stride+=bits;
        }
        words=(3+(stride*count+31)/32+2+1)&~1u;
    }
    bool beneficial(u32 count) const {return stride<64 && words<2*count;}
    void write(const CKeyQR* keys,u32 count,u32* dst) const {
        dst[0]=u16(lo[0])|(u32(u16(lo[1]))<<16);
        dst[1]=u16(lo[2])|(u32(u16(lo[3]))<<16);
        dst[2]=widths|(stride<<20);
        for(u32 i=0;i<count;++i) {
            const int v[]={keys[i].x,keys[i].y,keys[i].z,keys[i].w};
            u64 value=0;
            for(u32 j=0;j<4;++j)
                if(v[j]!=lo[j]) value|=u64(v[j]-lo[j])<<offsets[j];
            const u32 bit=i*stride, shift=bit&31;
            u32* data=dst+3+bit/32;
            data[0]|=u32(value<<shift);
            data[1]|=u32(value>>(32-shift));
            if(shift+stride>64) data[2]|=u32(value>>(64-shift));
        }
    }
};

inline CKeyQR decode(const u32* words,u32 key) {
    if(!(words[2]&flag)) return packed_motion_rotation::decode(words,key);
    const u32 entry=words[directory_header+key/block_keys];
    const u32* begin=words+(entry&~flag);
    if(entry&flag) {
        CKeyQR raw;
        memcpy(&raw,begin+2*(key%block_keys),sizeof(raw));
        return raw;
    }
    return packed_motion_rotation::decode(begin,key%block_keys);
}

inline void decode_pair(const u32* words,u32 first,u32 second,CKeyQR& a,CKeyQR& b) {
    if(!(words[2]&flag)) {
        a=packed_motion_rotation::decode(words,first);
        b=packed_motion_rotation::decode(words,second);
        return;
    }
    const u32 first_entry=words[directory_header+first/block_keys];
    const u32* base=words+(first_entry&~flag);
    if(first_entry&flag) memcpy(&a,base+2*(first%block_keys),sizeof(a));
    else a=packed_motion_rotation::decode(base,first%block_keys);
    if(first/block_keys!=second/block_keys) { b=decode(words,second); return; }
    if(first_entry&flag) memcpy(&b,base+2*(second%block_keys),sizeof(b));
    else b=packed_motion_rotation::decode(base,second%block_keys);
}

inline bool encode(const CKeyQR* keys,u32 count,xr_vector<u32>& scratch) {
    if(count<4 || count>0xffffff) return false;
    Range whole;
    whole.measure(keys,count);
    const u32 best=whole.beneficial(count)?whole.words:count*2;
    const u32 blocks=(count+block_keys-1)/block_keys;
    if(blocks>1) {
        scratch.assign((directory_header+blocks+1)&~1u,0);
        scratch[0]=count; scratch[1]=block_keys; scratch[2]=flag;
        u32 i=0;
        for(;i<blocks;++i) {
            const u32 first=i*block_keys;
            const u32 n=_min(u32(block_keys),count-first);
            Range range;
            range.measure(keys+first,n);
            const bool packed=range.beneficial(n);
            const u32 start=u32(scratch.size());
            const u32 end=start+(packed?range.words:2*n);
            if(end>=best) break;
            scratch[directory_header+i]=start|(packed?0:flag);
            scratch.resize(end,0);
            if(packed) range.write(keys+first,n,&scratch[start]);
            else memcpy(&scratch[start],keys+first,n*sizeof(CKeyQR));
        }
        if(i==blocks) return true;
    }
    if(!whole.beneficial(count)) return false;
    scratch.assign(whole.words,0);
    whole.write(keys,count,&scratch[0]);
    return true;
}
}
