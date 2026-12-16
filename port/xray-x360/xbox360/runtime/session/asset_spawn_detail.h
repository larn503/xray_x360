#pragma once

namespace asset_spawn_detail {
    enum Phase { Factory, Spawn, VoiceCollection, Visual, Count };

    struct PhaseCost {
        u64 ticks;
        u32 calls;
    };

    struct Open {
        u64 ticks, lookup, reader, vorbis;
        u32 files, streamed;
        u64 bytes;
    };

    struct Frame {
        PhaseCost phase[Count];
        Open audio;
    };

    struct Read {
        u64 calls, borrowed, fallback, checked, different, bytes;
        u64 ticks;
    };
}

extern "C" void xr_asset_spawn_detail_enable(bool enabled);
extern "C" u64 xr_asset_spawn_detail_begin();
extern "C" void xr_asset_spawn_detail_end(unsigned phase,u64 start);
extern "C" void xr_asset_spawn_detail_take(asset_spawn_detail::Frame* out);
extern "C" void xr_archive_audio_detail(asset_spawn_detail::Read* out);
extern "C" unsigned xr_archive_audio_mode;
extern "C" unsigned xr_archive_audio_thread;

namespace asset_spawn_detail {
    class Scope {
    public:
        explicit Scope(Phase phase):phase_(phase),start_(xr_asset_spawn_detail_begin()) {}
        ~Scope() { if (start_) xr_asset_spawn_detail_end(phase_,start_); }
        bool active() const { return start_!=0; }
        void finish() {
            if (!start_) return;
            xr_asset_spawn_detail_end(phase_,start_);
            start_=0;
        }

    private:
        Scope(const Scope&);
        Scope& operator=(const Scope&);
        Phase phase_;
        u64 start_;
    };
}
