extern "C" bool xr_copy_dds_archive_job(const CLocatorAPI* locator, const CLocatorAPI::file& member,
    char* path, u32 capacity, u32& archive_bytes);

namespace r1_dds_ahead {
namespace {
    enum { SlotCount = 8, FileLimit = 512*1024, CacheLimit = 2*1024*1024, KeepFrames = 32 };
    enum State { Empty, Pending, Reading, Ready, InUse };

    struct Slot {
        State state;
        string_path member, archive;
        u32 vfs, offset, length, crc, archive_bytes, reserved, submitted, order;
        u8* bytes;
    };

    Slot slots[SlotCount];
    Stats totals;
    unsigned mode;
    u32 order;
    HANDLE thread, wake;
    CRITICAL_SECTION guard;
    bool stopping;

    struct Lock {
        Lock() { EnterCriticalSection(&guard); }
        ~Lock() { LeaveCriticalSection(&guard); }
    };

    bool same_file(const Slot& slot, const CLocatorAPI::file& file)
    {
        return slot.state != Empty && slot.vfs == file.vfs && slot.offset == file.ptr &&
            slot.length == file.size_real && slot.crc == file.crc && !_stricmp(slot.member,file.name);
    }

    void discard(Slot& slot)
    {
        xr_free(slot.bytes);
        totals.resident_bytes -= slot.reserved;
        ZeroMemory(&slot,sizeof(slot));
    }

    DWORD WINAPI worker(void*)
    {
        for (;;) {
            WaitForSingleObject(wake,INFINITE);
            for (;;) {
                Slot* request = NULL;
                {
                    Lock lock;
                    if (stopping)
                        return 0;
                    for (unsigned i=0; i<SlotCount; ++i)
                        if (slots[i].state == Pending && (!request || slots[i].order < request->order))
                            request = &slots[i];
                    if (!request)
                        break;
                    request->state = Reading;
                }

                const u64 before = capture_texture_tick();
                const bool read = xr_read_archive_file_region(request->archive,request->archive_bytes,
                    request->offset,request->length,FileLimit,request->bytes);
                const u64 elapsed = capture_texture_tick() - before;
                {
                    Lock lock;
                    totals.read_ticks += elapsed;
                    if (read) {
                        totals.read_bytes += request->length;
                        ++totals.ready;
                        request->state = Ready;
                    } else {
                        ++totals.failed;
                        // The render thread releases the allocation on its next offer or on unload.
                        request->state = Ready;
                        request->member[0] = 0;
                    }
                }
            }
        }
    }

    class Lease {
        Slot* slot;
        Lease(const Lease&);
        Lease& operator=(const Lease&);
    public:
        explicit Lease(const CLocatorAPI::file* file) : slot(NULL)
        {
            if (!thread || !file || file->vfs == u32(-1) || file->size_real > FileLimit ||
                file->size_real != file->size_compressed)
                return;
            Lock lock;
            for (unsigned i=0; i<SlotCount; ++i) {
                if (same_file(slots[i],*file) && slots[i].state == Ready) {
                    slot = &slots[i];
                    slot->state = InUse;
                    return;
                }
            }
            ++totals.misses;
        }

        ~Lease()
        {
            if (slot) {
                Lock lock;
                discard(*slot);
            }
        }

        const u8* bytes() const { return slot ? slot->bytes : NULL; }
        u32 length() const { return slot ? slot->length : 0; }

        bool verify(LPCSTR path)
        {
            if (!slot || mode != 2)
                return slot != NULL;
            IReader* original = FS.r_open(path);
            const bool equal = original && original->length() == length() &&
                !memcmp(original->pointer(),bytes(),length());
            if (original) FS.r_close(original);
            ++totals.checked;
            if (!equal) {
                Lock lock;
                ++totals.different;
                discard(*slot);
                slot = NULL;
            }
            return equal;
        }
    };
}
}

extern "C" void xr_dds_ahead_config(unsigned selected)
{
    r1_dds_ahead::mode = selected;
}

extern "C" bool xr_dds_ahead_start()
{
    using namespace r1_dds_ahead;
    if (!mode) return false;
    if (thread) return true;
    wake = CreateEvent(NULL,FALSE,FALSE,NULL);
    if (!wake) return false;
    InitializeCriticalSection(&guard);
    stopping = false;
    thread = CreateThread(NULL,32*1024,worker,NULL,0,NULL);
    if (!thread) {
        CloseHandle(wake);
        wake = NULL;
        DeleteCriticalSection(&guard);
        return false;
    }
    SetThreadPriority(thread,THREAD_PRIORITY_BELOW_NORMAL);
    return true;
}

extern "C" void xr_dds_ahead_stop()
{
    using namespace r1_dds_ahead;
    if (!thread) return;
    {
        Lock lock;
        stopping = true;
    }
    SetEvent(wake);
    WaitForSingleObject(thread,INFINITE);
    CloseHandle(thread);
    CloseHandle(wake);
    thread = wake = NULL;
    for (unsigned i=0; i<SlotCount; ++i)
        discard(slots[i]);
    DeleteCriticalSection(&guard);
    ++totals.stopped;
}

extern "C" bool xr_dds_ahead_offer(const CTexture& texture, u32 frame)
{
    using namespace r1_dds_ahead;
    if (!thread || texture.flags.bLoaded) return true;
    const char* name = *texture.cName;
    if (!name || !*name || *name == '$') return true;
    string_path path, normalized;
    if (!resolve_dds(name,normalized,path) || !_strnicmp(normalized,"terrain",7) ||
        !_strnicmp(normalized,"map",3))
        return true;
    const CLocatorAPI::file* file = FS.exist(path);
    if (!file || file->size_real > FileLimit || strlen(file->name) >= sizeof(path)) return true;
    string_path archive;
    u32 archive_bytes;
    if (!xr_copy_dds_archive_job(&FS,*file,archive,sizeof(archive),archive_bytes)) return true;

    Lock lock;
    ++totals.candidates;
    Slot* available = NULL;
    Slot* oldest = NULL;
    unsigned waiting = 0;
    for (unsigned i=0; i<SlotCount; ++i) {
        Slot& slot = slots[i];
        if (same_file(slot,*file)) return true;
        if (slot.state == Empty) available = &slot;
        else if (slot.state == Pending) ++waiting;
        else if (slot.state == Ready && (!slot.member[0] || frame-slot.submitted >= KeepFrames)) {
            if (!oldest || slot.order < oldest->order) oldest = &slot;
        }
    }
    if (waiting >= 2) return false;

    const u32 reserved = (file->size_real + 4095) & ~4095u;
    if (!available || reserved > CacheLimit - totals.resident_bytes) {
        if (!oldest) return false;
        discard(*oldest);
        available = oldest;
        ++totals.replaced;
    }
    if (reserved > CacheLimit - totals.resident_bytes) return false;
    MEMORYSTATUS memory = {};
    memory.dwLength = sizeof(memory);
    GlobalMemoryStatus(&memory);
    if (memory.dwAvailPhys < 32u*1024*1024 + reserved) return false;
    u8* data = xr_alloc<u8>(reserved);
    if (!data) return true;

    strcpy_s(available->member,file->name);
    strcpy_s(available->archive,archive);
    available->vfs = file->vfs;
    available->offset = file->ptr;
    available->length = file->size_real;
    available->crc = file->crc;
    available->archive_bytes = archive_bytes;
    available->reserved = reserved;
    available->submitted = frame;
    available->order = ++order;
    available->bytes = data;
    available->state = Pending;
    totals.resident_bytes += reserved;
    totals.peak_bytes = _max(totals.peak_bytes,totals.resident_bytes);
    ++totals.queued;
    SetEvent(wake);
    return true;
}

extern "C" void xr_dds_ahead_stats(r1_dds_ahead::Stats* out)
{
    using namespace r1_dds_ahead;
    if (thread) {
        Lock lock;
        *out = totals;
    } else *out = totals;
}
