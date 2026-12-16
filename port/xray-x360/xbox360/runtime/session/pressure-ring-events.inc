// Bounded diagnostic. Event writes run under the existing SDK accounting lock.
namespace frame_pressure {
    enum { Frames=32, Events=256 };
    struct Frame {
        DWORD seq, frame, free, physical, heap, virt, pool, rest, sdk, pcm, event_seq;
    };
    struct Event {
        DWORD seq, frame, op, caller, kind, requested, excess;
    };
    struct Music { DWORD seq, frame, key, target, closing, before, after; LONG heap, virt, phys; };
    struct Image {
        DWORD magic, version, bytes, reason, frame, frame_count, event_count;
        DWORD state_calls, state_failed, state_allocs, state_alloc_bytes, state_max_request;
        DWORD last_hr, state_last_calls, state_last_bytes, state_last_failed_bytes;
        DWORD music_count, state_bytes_wraps;
        Frame frames[Frames];
        Event events[Events];
        Music music[128];
    };
    static Image ring, copy;
    static DWORD alloc_thread, current_frame, band_mask, collected;
    static DWORD call_allocs, call_bytes, call_failed_bytes;
    static bool enabled, started, large_drop, io_failed;

    // Caller holds sdk_memory::lock.
    static void event(DWORD op,DWORD pc,DWORD attr,DWORD bytes,DWORD excess) {
        if (!enabled) return;
        const bool in_create=alloc_thread && alloc_thread==GetCurrentThreadId();
        if (in_create && op!=2) {
            ++ring.state_allocs; ++call_allocs;
            if (op==0) { if(ring.state_alloc_bytes>MAXDWORD-bytes) ++ring.state_bytes_wraps; ring.state_alloc_bytes+=bytes; call_bytes+=bytes; }
            else call_failed_bytes=bytes;
            if (bytes>ring.state_max_request) ring.state_max_request=bytes;
        }
        if (bytes<4096 && op!=1 && !in_create) return;
        const DWORD seq=++ring.event_count;
        Event& e=ring.events[(seq-1)%Events];
        e.seq=seq; e.frame=current_frame; e.op=op+(in_create?4:0);
        e.caller=pc; e.kind=attr; e.requested=bytes; e.excess=excess;
    }
}
