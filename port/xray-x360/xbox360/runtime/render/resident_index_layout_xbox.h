#pragma once
// R1 visuals address contiguous little-endian index lists. Share only byte-identical lists.
#include <algorithm>
#include <map>
#include <vector>

class ResidentIndexLayout {
    struct Range {
        unsigned visual,buffer,first,count,field,replacement;
        bool operator<(const Range& rhs) const {
            if(buffer!=rhs.buffer)return buffer<rhs.buffer;
            if(first!=rhs.first)return first<rhs.first;
            return count<rhs.count;
        }
    };
    struct Unique { unsigned source,dest,count; };
    typedef std::vector<Range> Ranges;
    Ranges ranges;
    std::map<unsigned,Range> changed;

    bool scan(IReader& directory,unsigned buffers) {
        const BYTE* data=static_cast<const BYTE*>(directory.pointer());
        const unsigned size=directory.elapsed();
        std::map<unsigned,bool> ids;
        for(unsigned pos=0;pos<size;){
            if(size-pos<8)return false;
            const unsigned id=xr_read_le32(data+pos),len=xr_read_le32(data+pos+4);pos+=8;
            if(id>=size/8 || ids.count(id) || len>size-pos)return false;
            ids[id]=true;
            Range r={};r.visual=id;
            unsigned type=~0u;
            for(unsigned offset=0;offset<len;){
                if(len-offset<8)return false;
                const BYTE* h=data+pos+offset;
                const unsigned tag=xr_read_le32(h),n=xr_read_le32(h+4);offset+=8;
                if(n>len-offset)return false;
                if(tag==OGF_HEADER){
                    xr_ogf_header_fields header;
                    if(type!=~0u || !xr_ogf_decode_header_le(h+8,n,&header))return false;
                    type=header.type;
                }else if(tag==OGF_GCONTAINER){
                    xr_ogf_geometry_fields mesh;
                    if(r.count || !xr_ogf_decode_geometry_le(h+8,n,&mesh) || mesh.index_buffer>=buffers)return false;
                    r.buffer=mesh.index_buffer;r.first=mesh.index_base;r.count=mesh.index_count;
                    r.field=offset+16;
                }else if(tag!=OGF_CHILDREN_L && tag!=OGF_LODDEF2 && tag!=OGF_SWIDATA &&
                         tag!=OGF_SWICONTAINER && tag!=OGF_TREEDEF2 && tag!=OGF_FASTPATH)return false;
                offset+=n;
            }
            if(type==MT_NORMAL || type==MT_PROGRESSIVE || type==MT_TREE_ST || type==MT_TREE_PM){
                if(!r.count)return false;
                ranges.push_back(r);
            }else if((type!=MT_HIERRARHY && type!=MT_LOD) || r.count)return false;
            pos+=len;
        }
        return !ids.empty() && ids.rbegin()->first==ids.size()-1;
    }

    unsigned pack(IDirect3DIndexBuffer9*& buffer,size_t begin,size_t end) {
        D3DINDEXBUFFER_DESC desc;
        if(FAILED(buffer->GetDesc(&desc)) || desc.Format!=D3DFMT_LE_INDEX16 || desc.Size%2)return 0;
        const unsigned count=desc.Size/2;
        unsigned covered=0;
        for(size_t i=begin;i<end;++i){
            const Range& r=ranges[i];
            if(i!=begin && r.first==ranges[i-1].first && r.count==ranges[i-1].count)continue;
            if(r.first!=covered || r.count>count-covered)return 0;
            covered+=r.count;
        }
        if(covered!=count)return 0;
        void* ptr=NULL;
        if(FAILED(buffer->Lock(0,0,&ptr,D3DLOCK_READONLY)))return 0;
        const BYTE* source=static_cast<const BYTE*>(ptr);
        std::vector<Unique> unique;
        typedef std::multimap<unsigned,unsigned> Hashes;
        Hashes hashes;
        unsigned used=0;
        for(size_t i=begin;i<end;++i){
            Range& r=ranges[i];
            if(i!=begin && r.first==ranges[i-1].first && r.count==ranges[i-1].count){
                r.replacement=ranges[i-1].replacement;continue;
            }
            const BYTE* bytes=source+r.first*2;
            // A sampled hash selects candidates; a full byte comparison decides equality.
            unsigned key=r.count;
            for(unsigned j=0;j<8;++j)key=key*16777619u ^ xr_read_le16(bytes+(unsigned(__int64(r.count-1)*j/7))*2);
            std::pair<Hashes::iterator,Hashes::iterator> bucket=hashes.equal_range(key);
            Hashes::iterator hit=bucket.first;
            for(;hit!=bucket.second;++hit){
                const Unique& u=unique[hit->second];
                if(u.count==r.count && memcmp(source+2*u.source,bytes,r.count*2)==0)break;
            }
            if(hit!=bucket.second){r.replacement=unique[hit->second].dest;continue;}
            Unique u={r.first,used,r.count};hashes.insert(std::make_pair(key,(unsigned)unique.size()));
            unique.push_back(u);r.replacement=used;used+=r.count;
        }
        IDirect3DIndexBuffer9* packed=NULL;
        if(count-used>=2048 && SUCCEEDED(HW.pDevice->CreateIndexBuffer(used*2,desc.Usage,desc.Format,desc.Pool,&packed,NULL))){
            void* mapped=NULL;
            if(SUCCEEDED(packed->Lock(0,0,&mapped,0))){
                BYTE* dest=static_cast<BYTE*>(mapped);
                for(size_t u=0;u<unique.size();++u)CopyMemory(dest+2*unique[u].dest,source+2*unique[u].source,2*unique[u].count);
                bool same=true;
                for(size_t i=begin;i<end && same;++i){
                    const Range& r=ranges[i];
                    same=!memcmp(dest+2*r.replacement,source+2*r.first,2*r.count);
                }
                if(FAILED(packed->Unlock()) || !same){packed->Release();packed=NULL;}
            }else{packed->Release();packed=NULL;}
        }
        if(FAILED(buffer->Unlock()))FATAL("Cannot unlock resident level indices");
        if(!packed)return 0;
        for(size_t i=begin;i<end;++i)if(ranges[i].replacement!=ranges[i].first)changed[ranges[i].visual]=ranges[i];
        buffer->Release();buffer=packed;
        return (count-used)*2;
    }
public:
    template<class Buffers> unsigned prepare(IReader& directory,Buffers& buffers) {
        if(!scan(directory,buffers.size()))return 0;
        std::sort(ranges.begin(),ranges.end());
        unsigned saved=0;
        for(size_t first=0;first<ranges.size();){
            size_t end=first+1;
            while(end<ranges.size() && ranges[end].buffer==ranges[first].buffer)++end;
            saved+=pack(buffers[ranges[first].buffer],first,end);first=end;
        }
        return saved;
    }
    void load(IRender_Visual* visual,unsigned id,IReader* chunk) const {
        std::map<unsigned,Range>::const_iterator it=changed.find(id);
        if(it==changed.end()){visual->Load(NULL,chunk,0);return;}
        const Range& r=it->second;
        chunk->seek(0);
        const BYTE* start=static_cast<const BYTE*>(chunk->pointer());
        R_ASSERT2(r.field+4<=unsigned(chunk->length()) && xr_read_le32(start+r.field)==r.first,"Resident index offset mismatch");
        std::vector<BYTE> copy(start,start+chunk->length());
        for(unsigned i=0;i<4;++i)copy[r.field+i]=BYTE(r.replacement>>(i*8));
        IReader view(&copy[0],chunk->length());visual->Load(NULL,&view,0);
    }
};
