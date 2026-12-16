// Only linked by the isolated Core-page experiment. All ledger writes and
// the bitmap copy run under the existing Core accounting lock.
namespace core_pages {
    enum { PageShift=12, PagesPerSlab=256, SlabLimit=768, Words=8 };
    struct Masks { unsigned seen[Words], live[Words]; };
    struct Slab { Masks masks; unsigned short refs[PagesPerSlab]; };
    static unsigned short directory[4096], keys[SlabLimit];
    static Slab slabs[SlabLimit];
    static Masks captured[SlabLimit];
    static unsigned count, errors, captured_count, captured_errors;

    static void change(DWORD address, DWORD bytes, bool add) {
        if (!bytes) return;
        const u64 last = u64(address) + bytes - 1;
        if (!address || last > 0xffffffffull) { ++errors; return; }
        for (unsigned page=address>>PageShift; page<=unsigned(last>>PageShift); ++page) {
            const unsigned key=page/PagesPerSlab, offset=page%PagesPerSlab;
            unsigned index=directory[key];
            if (!index) {
                if (!add || count==SlabLimit) { ++errors; return; }
                keys[count]=static_cast<unsigned short>(key);
                directory[key]=static_cast<unsigned short>(++count);
                index=count;
            }
            Slab& s=slabs[index-1];
            unsigned short& refs=s.refs[offset];
            const unsigned bit=1u<<(offset%32), word=offset/32;
            if (add) {
                if (refs==0xffff) { ++errors; return; }
                ++refs;
                s.masks.seen[word]|=bit;
                s.masks.live[word]|=bit;
            } else {
                if (!refs) { ++errors; return; }
                if (!--refs) s.masks.live[word]&=~bit;
            }
        }
    }
}
extern "C" void xr_page_change(void* old_pointer, DWORD old_size, void* new_pointer, DWORD new_size) {
    core_pages::change(DWORD(old_pointer),old_size,false);
    core_pages::change(DWORD(new_pointer),new_size,true);
}
extern "C" void xr_page_copy_masks() {
    using namespace core_pages;
    captured_count=count;
    captured_errors=errors;
    for (unsigned i=0;i<count;++i) captured[i]=slabs[i].masks;
}
extern "C" void xr_page_snapshot(u64* live_bytes);
namespace core_pages {
    static void format(char (&row)[320]) {
        LARGE_INTEGER start, end, hz;
        QueryPerformanceFrequency(&hz);
        QueryPerformanceCounter(&start);
        u64 bytes=0;
        xr_page_snapshot(&bytes);
        unsigned seen=0, live=0, empty_commit=0, empty_other=0, bad_live=0, bad_query=0;
        unsigned queries=0;
        for (unsigned i=0;i<captured_count;++i) {
            u64 region_end=0;
            DWORD state=0;
            for (unsigned j=0;j<PagesPerSlab;++j) {
                const unsigned bit=1u<<(j%32);
                if (!(captured[i].seen[j/32]&bit)) continue;
                ++seen;
                const bool occupied=(captured[i].live[j/32]&bit)!=0;
                if (occupied) ++live;
                const DWORD address=(DWORD(keys[i])<<20)|(j<<PageShift);
                if (address>=region_end) {
                    MEMORY_BASIC_INFORMATION info;
                    ++queries;
                    if (!heap_regions::region(address,info)) { ++bad_query; continue; }
                    region_end=u64(DWORD(info.BaseAddress))+info.RegionSize;
                    state=info.State;
                }
                if (u64(address)+(1u<<PageShift)>region_end) { ++bad_query; continue; }
                if (occupied) { if (state!=MEM_COMMIT) ++bad_live; }
                else if (state==MEM_COMMIT) ++empty_commit;
                else if (state==MEM_RESERVE || state==MEM_FREE) ++empty_other;
                else ++bad_query;
            }
        }
        QueryPerformanceCounter(&end);
        sprintf_s(row,sizeof(row),"cp_bytes=%I64u cp_seen=%u cp_live=%u cp_empty_commit=%u "
            "cp_empty_other=%u cp_bad_live=%u cp_bad_query=%u cp_errors=%u cp_slabs=%u cp_queries=%u cp_us=%I64d",
            bytes,seen,live,empty_commit,empty_other,bad_live,bad_query,captured_errors,captured_count,queries,
            (end.QuadPart-start.QuadPart)*1000000/hz.QuadPart);
    }
}
