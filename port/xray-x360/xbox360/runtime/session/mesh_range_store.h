#pragma once
// Immutable geometry ranges owned by the loaded level. Every miss uses its original stream.
class MeshRangeStore {
    struct Range { u32 pos, bytes, packed; };
    struct BySize {
        bool operator()(const Range& a,const Range& b) const {
            return a.bytes==b.bytes ? a.pos<b.pos : a.bytes<b.bytes;
        }
    };
    struct ByOffset {
        bool operator()(const Range& a,const Range& b) const {
            return a.pos==b.pos ? a.bytes>b.bytes : a.pos<b.pos;
        }
    };
    xr_vector<Range> ranges;
    BYTE* storage;
    u32 used, hits, misses;
    u64 hitBytes;
public:
    MeshRangeStore():storage(NULL),used(0),hits(0),misses(0),hitBytes(0) {}
    void consider(u32 pos,u32 bytes,u32 extent,u32 limit) {
        if(!bytes || bytes>limit || pos>extent || bytes>extent-pos || ranges.size()>=65536) return;
        Range item={pos,bytes,0};ranges.push_back(item);
    }
    u32 plan(u32 limit) {
        if(ranges.empty())return 0;
        std::sort(ranges.begin(),ranges.end(),ByOffset());
        u32 count=0;
        for(u32 i=0;i<ranges.size();++i)
            if(!count || ranges[count-1].pos!=ranges[i].pos) ranges[count++]=ranges[i];
        ranges.resize(count);
        std::sort(ranges.begin(),ranges.end(),BySize());
        u32 reserved=0;
        count=0;
        while(count<ranges.size() && ranges[count].bytes<=limit-reserved)
            reserved+=ranges[count++].bytes;
        ranges.resize(count);
        std::sort(ranges.begin(),ranges.end(),ByOffset());
        count=0;
        for(u32 i=0;i<ranges.size();++i){
            const Range next=ranges[i];
            if(count && next.pos<=ranges[count-1].pos+ranges[count-1].bytes){
                Range& last=ranges[count-1];
                last.bytes=_max(last.bytes,next.pos+next.bytes-last.pos);
            }else ranges[count++]=next;
        }
        ranges.resize(count);
        for(u32 i=0;i<count;++i){ranges[i].packed=used;used+=ranges[i].bytes;}
        xr_vector<Range>(ranges).swap(ranges);
        return used;
    }
    u32 span_count() const { return ranges.size(); }
    void span(u32 i,u32& pos,u32& bytes,u32& packed) const {
        pos=ranges[i].pos;bytes=ranges[i].bytes;packed=ranges[i].packed;
    }
    void fill(CStreamReader& input,BYTE* destination) const {
        const u32 saved=input.tell();
        for(u32 i=0;i<ranges.size();++i){
            const Range& r=ranges[i];input.seek(r.pos);input.r(destination+r.packed,r.bytes);
        }
        input.seek(saved);
    }
    void build_cpu(CStreamReader& input) {
        if(!used)return;
        storage=(BYTE*)VirtualAlloc(NULL,used,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
        if(storage)fill(input,storage);
        else {used=0;xr_vector<Range>().swap(ranges);}
    }
    void build(CStreamReader& input,u32 limit) {plan(limit);build_cpu(input);}
    bool locate(u32 pos,u32 bytes,u32& result) const {
        if(!used || !bytes)return false;
        u32 lo=0,hi=ranges.size();
        while(lo<hi){const u32 mid=lo+(hi-lo)/2;if(ranges[mid].pos<=pos)lo=mid+1;else hi=mid;}
        if(lo){const Range& r=ranges[lo-1];const u32 offset=pos-r.pos;
            if(offset<=r.bytes && bytes<=r.bytes-offset){
                result=r.packed+offset;return true;
            }
        }
        return false;
    }
    bool offset(u32 pos,u32 bytes,u32& result) {
        if(!used || !bytes)return false;
        if(locate(pos,bytes,result)){++hits;hitBytes+=bytes;return true;}
        ++misses;return false;
    }
    const BYTE* lookup(u32 pos,u32 bytes) {
        u32 at=0;
        return storage && offset(pos,bytes,at) ? storage+at : NULL;
    }
    void reset(const char* kind) {
        Msg("R1_MESH_RANGES kind=%s bytes=%u intervals=%u table=%u hits=%u misses=%u hit_bytes=%I64u",
            kind,used,ranges.size(),ranges.capacity()*sizeof(Range),hits,misses,hitBytes);
        if(storage)VirtualFree(storage,0,MEM_RELEASE);
        storage=NULL;used=hits=misses=0;hitBytes=0;xr_vector<Range>().swap(ranges);
    }
};
