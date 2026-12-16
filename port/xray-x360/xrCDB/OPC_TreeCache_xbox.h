// Derived cache for the positive-first, non-quantized Xbox tree.
// The topology byte identifies leaf children. Internal children appear in
// traversal order; only leaf triangle IDs occupy space on disk.
#pragma once

namespace cform_cache {
    enum { version = 1, nodes_per_block = 1024, header_bytes = 36, max_block = nodes_per_block * 33 };

    struct Key {
        u32 vertices, triangles, rules, vertices_crc, triangles_crc;
    };

    inline void put(u8* p, u32 value)
    {
        p[0]=u8(value>>24); p[1]=u8(value>>16); p[2]=u8(value>>8); p[3]=u8(value);
    }

    inline u32 get(const u8* p)
    {
        return (u32(p[0])<<24) | (u32(p[1])<<16) | (u32(p[2])<<8) | p[3];
    }

    inline void header(const Key& k, u8* p)
    {
        memcpy(p,"XCBT",4);
        put(p+4,version); put(p+8,k.vertices); put(p+12,k.triangles);
        put(p+16,k.rules); put(p+20,k.vertices_crc); put(p+24,k.triangles_crc);
        put(p+28,nodes_per_block); put(p+32,crc32(p,32));
    }

    inline u64 disk_size(u32 triangles)
    {
        const u64 nodes = u64(triangles)-1;
        // 6 floats and 1 tag per internal node; every primitive occurs once.
        return header_bytes + nodes*25 + u64(triangles)*4 +
            ((nodes+nodes_per_block-1)/nodes_per_block)*12;
    }

    inline bool read_all(HANDLE f, void* data, DWORD size)
    {
        DWORD got=0;
        return ReadFile(f,data,size,&got,NULL) && got==size;
    }

    inline bool write_all(HANDLE f, const void* data, DWORD size)
    {
        DWORD sent=0;
        return WriteFile(f,data,size,&sent,NULL) && sent==size;
    }

    // FATX/USB pays for each transfer. Keep the validation groups independent
    // on disk but combine their headers and bodies into large sequential I/O.
    enum { transfer_bytes = 256*1024 };

    class Writer {
        HANDLE file;
        xr_vector<u8> buffer;
        u32 used;
    public:
        explicit Writer(HANDLE f): file(f),buffer(transfer_bytes),used(0) {}
        bool append(const u8* data,u32 bytes)
        {
            while (bytes) {
                const u32 n=_min(bytes,u32(transfer_bytes)-used);
                memcpy(&buffer[used],data,n);
                used+=n; data+=n; bytes-=n;
                if (used==transfer_bytes) {
                    if (!write_all(file,&buffer[0],used)) return false;
                    used=0;
                }
            }
            return true;
        }
        bool finish()
        {
            return (!used || write_all(file,&buffer[0],used)) && FlushFileBuffers(file);
        }
    };

    class Reader {
        HANDLE file;
        xr_vector<u8> buffer;
        u64 remaining;
        u32 position,available,capacity;
    public:
        Reader(HANDLE f,u64 bytes): file(f),buffer(transfer_bytes),remaining(bytes),
            position(0),available(0),capacity(transfer_bytes-header_bytes) {}
        bool take(u8* dst,u32 bytes)
        {
            while (bytes) {
                if (position==available) {
                    available=remaining<capacity?u32(remaining):capacity;
                    if (!available || !read_all(file,&buffer[0],available)) return false;
                    remaining-=available;
                    capacity=transfer_bytes;
                    position=0;
                }
                const u32 n=_min(bytes,available-position);
                memcpy(dst,&buffer[position],n);
                position+=n; dst+=n; bytes-=n;
            }
            return true;
        }
    };

    inline bool bounds_word(u32 word, unsigned axis)
    {
        return (word & 0x7f800000u)!=0x7f800000u &&
            (axis<3 || !(word>>31) || (word<<1)==0);
    }

    // Both sides use a single bounded staging block independent of level size.
    // Data in node memory is host-endian; disk floats retain their exact bits.
    template<class Input>
    inline bool write_tree_data(HANDLE f,const Key& key,const Input& input)
    {
        C_ASSERT(sizeof(Opcode::CollisionAABB)==24);
        u8 meta[header_bytes];
        header(key,meta);
        Writer output(f);
        if (!output.append(meta,sizeof(meta))) return false;
        xr_vector<u8> block(max_block);
        xr_vector<u32> pending;
        pending.push_back(0);
        const u32 count=key.triangles-1;
        for (u32 start=0; start<count;) {
            u32 used=0;
            const u32 group=_min(u32(nodes_per_block),count-start);
            for (u32 j=0; j<group; ++j) {
                const u32 index=start+j;
                if (pending.empty() || pending.back()!=index) return false;
                pending.pop_back();
                u32 words[6];
                memcpy(words,&input.bounds(index),sizeof(words));
                for (unsigned w=0; w<6; ++w) {
                    if (!bounds_word(words[w],w)) return false;
                    put(&block[used],words[w]); used+=4;
                }
                const u32 links[2]={input.child(index,false),input.child(index,true)};
                block[used++]=u8((links[0]&1) | ((links[1]&1)<<1));
                for (unsigned side=0; side<2; ++side) {
                    if (links[side]&1) {
                        const u32 id=u32(links[side]>>1);
                        if (id>=key.triangles) return false;
                        put(&block[used],id); used+=4;
                    }
                }
                if (!(links[1]&1)) pending.push_back(links[1]>>1);
                if (!(links[0]&1)) pending.push_back(links[0]>>1);
            }
            u8 record[12];
            put(record,start); put(record+4,used); put(record+8,crc32(&block[0],used));
            if (!output.append(record,sizeof(record)) || !output.append(&block[0],used)) return false;
            start+=group;
        }
        return pending.empty() && output.finish();
    }

    struct PointerTreeInput {
        const Opcode::AABBNoLeafNode* nodes;
        const Opcode::CollisionAABB& bounds(u32 i) const { return nodes[i].mAABB; }
        u32 child(u32 i,bool negative) const {
            const uintptr_t link=negative ? nodes[i].mData2 : nodes[i].mData;
            return (link&1) ? u32(link) : u32((reinterpret_cast<const Opcode::AABBNoLeafNode*>(link)-nodes)*2);
        }
    };

    inline bool write_tree(HANDLE f,const Key& key,const Opcode::AABBNoLeafNode* nodes)
    {
        const PointerTreeInput input={nodes};
        return write_tree_data(f,key,input);
    }

    inline bool match_header(HANDLE f, const Key& key)
    {
        if (key.triangles<2) return false;
        DWORD high=0;
        DWORD low=GetFileSize(f,&high);
        if ((u64(high)<<32 | low)!=disk_size(key.triangles)) return false;
        u8 expected[header_bytes], actual[header_bytes];
        header(key,expected);
        return read_all(f,actual,sizeof(actual)) && !memcmp(expected,actual,sizeof(actual));
    }

    class PointerTreeOutput {
        Opcode::AABBNoLeafNode* nodes;
        uintptr_t native_link(u32 link) const
        {
            return (link&1) ? uintptr_t(link) : uintptr_t(nodes+(link>>1));
        }
    public:
        explicit PointerTreeOutput(Opcode::AABBNoLeafNode* p): nodes(p) {}
        Opcode::CollisionAABB& bounds(u32 i) { return nodes[i].mAABB; }
        bool set_children(u32 i,u32 positive,u32 negative)
        {
            nodes[i].mData=native_link(positive);
            nodes[i].mData2=native_link(negative);
            return true;
        }
    };

    // Both output layouts receive validated preorder links directly. No
    // second node array is needed to relocate the cached tree.
    template<class Output>
    inline bool read_tree(HANDLE f, const Key& key, Output& output)
    {
        const u32 count=key.triangles-1;
        Reader input(f,disk_size(key.triangles)-header_bytes);
        xr_vector<u8> seen((key.triangles+7)/8,0);
        xr_vector<u8> block(max_block);
        // Traversals use recursion in the original collider. Pathologically
        // deep cached input must fall back to the trusted source builder.
        // Only a parent with two internal children needs a deferred link:
        // its negative child starts after the entire positive subtree.
        const u32 no_parent=u32(-1);
        struct Branch { u32 deferred_parent, depth; };
        Branch pending[256];
        unsigned waiting=1;
        pending[0].deferred_parent=no_parent;
        pending[0].depth=0;
        u32 leaves=0;
        for (u32 start=0; start<count;) {
            u8 record[12];
            if (!input.take(record,sizeof(record)) || get(record)!=start) return false;
            const u32 group=_min(u32(nodes_per_block),count-start);
            const u32 size=get(record+4);
            if (size<group*25 || size>group*33 || !input.take(&block[0],size) ||
                get(record+8)!=crc32(&block[0],size)) return false;
            u32 used=0;
            for (u32 j=0; j<group; ++j) {
                if (!waiting || size-used<25) return false;
                const u32 index=start+j;
                const Branch target=pending[--waiting];
                if (target.deferred_parent!=no_parent && !output.set_children(target.deferred_parent,
                    (target.deferred_parent+1)*2,index*2)) return false;
                u32 words[6];
                for (unsigned w=0; w<6; ++w) {
                    words[w]=get(&block[used]); used+=4;
                    if (!bounds_word(words[w],w)) return false;
                }
                memcpy(&output.bounds(index),words,sizeof(words));
                const u8 flags=block[used++];
                if (flags>3) return false;
                u32 links[2]={(index+1)*2,(index+1)*2};
                for (unsigned side=0; side<2; ++side) {
                    if (flags & (1u<<side)) {
                        if (size-used<4) return false;
                        const u32 id=get(&block[used]); used+=4;
                        if (id>=key.triangles) return false;
                        const u8 mask=u8(1u<<(id&7));
                        if (seen[id>>3]&mask) return false;
                        seen[id>>3]|=mask;
                        links[side]=(id<<1)|1;
                        ++leaves;
                    }
                }
                if (flags!=3 && index+1>=count) return false;
                if (flags && !output.set_children(index,links[0],links[1])) return false;
                for (int child=1; child>=0; --child) {
                    if (!(flags & (1u<<child))) {
                        if (target.depth>=255 || waiting>=256) return false;
                        pending[waiting].deferred_parent=(!flags && child==1) ? index : no_parent;
                        pending[waiting++].depth=target.depth+1;
                    }
                }
            }
            if (used!=size) return false;
            start+=group;
        }
        return !waiting && leaves==key.triangles;
    }

    inline bool read_nodes(HANDLE f,const Key& key,Opcode::AABBNoLeafNode* nodes)
    {
        PointerTreeOutput output(nodes);
        return read_tree(f,key,output);
    }
}
