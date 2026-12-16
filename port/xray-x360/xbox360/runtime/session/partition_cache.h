#pragma once
#include <string.h>

template<unsigned Capacity, unsigned Protected>
struct RetainedPages {
    enum { pageBytes=4096, sectorBytes=512, empty=0xffff };
    struct Slot {
        unsigned page;
        unsigned short newer, older, next;
        unsigned char mask;
        bool hot;
    };
    struct Queue { unsigned short newest, oldest; };
    unsigned short buckets[Capacity];
    Slot slots[Capacity];
    Queue queues[2];
    unsigned short used, protectedCount;
    unsigned char bytes[Capacity][pageBytes];

    void initialize() {
        memset(buckets,0xff,sizeof(buckets));
        memset(queues,0xff,sizeof(queues));
        used=protectedCount=0;
    }

    unsigned short locate(unsigned page) const {
        unsigned short i=buckets[page%Capacity];
        while(i!=empty && slots[i].page!=page) i=slots[i].next;
        return i;
    }

    void detach(unsigned short index) {
        Slot& slot=slots[index];
        Queue& queue=queues[slot.hot];
        if(slot.newer==empty) queue.newest=slot.older;
        else slots[slot.newer].older=slot.older;
        if(slot.older==empty) queue.oldest=slot.newer;
        else slots[slot.older].newer=slot.newer;
    }

    void prepend(unsigned short index) {
        Slot& slot=slots[index];
        Queue& queue=queues[slot.hot];
        slot.newer=empty;
        slot.older=queue.newest;
        if(queue.newest==empty) queue.oldest=index;
        else slots[queue.newest].newer=index;
        queue.newest=index;
    }

    void recent(unsigned short index) {
        if(queues[slots[index].hot].newest==index) return;
        detach(index);
        prepend(index);
    }

    void promote(unsigned short index) {
        if(slots[index].hot) {
            recent(index);
            return;
        }
        detach(index);
        slots[index].hot=true;
        prepend(index);
        if(++protectedCount>Protected) {
            const unsigned short demoted=queues[1].oldest;
            detach(demoted);
            slots[demoted].hot=false;
            prepend(demoted);
            --protectedCount;
        }
    }

    unsigned short insert(unsigned page) {
        unsigned short index;
        if(used<Capacity) index=used++;
        else {
            index=queues[0].oldest;
            detach(index);
            unsigned short* link=&buckets[slots[index].page%Capacity];
            while(*link!=index) link=&slots[*link].next;
            *link=slots[index].next;
        }
        Slot& slot=slots[index];
        slot.page=page;
        slot.mask=0;
        slot.hot=false;
        slot.next=buckets[page%Capacity];
        buckets[page%Capacity]=index;
        prepend(index);
        return index;
    }

    const unsigned char* find(unsigned offset) {
        const unsigned inPage=offset%pageBytes;
        const unsigned short index=locate(offset/pageBytes);
        if(index==empty || !(slots[index].mask & (1u<<(inPage/sectorBytes)))) return 0;
        promote(index);
        return bytes[index]+inPage;
    }

    void copy_edges(unsigned offset,unsigned length,unsigned char* target,unsigned& first,unsigned& last) {
        first=offset;
        last=offset+length;
        while(first<last) {
            const unsigned char* cached=find(first);
            if(!cached) break;
            unsigned count=sectorBytes-first%sectorBytes;
            if(count>last-first) count=last-first;
            memcpy(target+first-offset,cached,count);
            first+=count;
        }
        while(last>first) {
            const unsigned char* cached=find(last-1);
            if(!cached) break;
            unsigned count=(last-1)%sectorBytes+1;
            if(count>last-first) count=last-first;
            memcpy(target+last-offset-count,cached-(count-1),count);
            last-=count;
        }
    }

    void remember(unsigned first,unsigned last,const unsigned char* source) {
        const unsigned begin=first;
        first+=(sectorBytes-first%sectorBytes)%sectorBytes;
        for(; first<last && last-first>=sectorBytes; first+=sectorBytes) {
            const unsigned page=first/pageBytes;
            const unsigned inPage=first%pageBytes;
            unsigned short index=locate(page);
            if(index==empty) index=insert(page);
            else recent(index);
            memcpy(bytes[index]+inPage,source+first-begin,sectorBytes);
            slots[index].mask|=static_cast<unsigned char>(1u<<(inPage/sectorBytes));
        }
    }
};

struct PartitionedGeometry {
    RetainedPages<64,48> vertex;
    RetainedPages<448,336> index;
    void initialize() { vertex.initialize(); index.initialize(); }
    void copy_edges(bool vertices,unsigned offset,unsigned length,unsigned char* target,unsigned& first,unsigned& last) {
        if(vertices) vertex.copy_edges(offset,length,target,first,last);
        else index.copy_edges(offset,length,target,first,last);
    }
    void remember(bool vertices,unsigned first,unsigned last,const unsigned char* source) {
        if(vertices) vertex.remember(first,last,source);
        else index.remember(first,last,source);
    }
};
