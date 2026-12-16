#include "sound_source_trace.h"

namespace {
    DWORD sound_source_thread;
    sound_source_trace::Frame sound_source_frame;

    u64 sound_source_now()
    {
        LARGE_INTEGER now;
        QueryPerformanceCounter(&now);
        return now.QuadPart;
    }

    struct SoundSourceTrace {
        const char* name;
        const u64 start;
        u64 opened;

        explicit SoundSourceTrace(const char* file) : name(file),
            start(sound_source_thread && GetCurrentThreadId()==sound_source_thread ? sound_source_now() : 0),opened(0) {}

        void open_done()
        {
            if (start) opened=sound_source_now();
        }

        ~SoundSourceTrace()
        {
            if (!opened) return;
            const u64 end=sound_source_now();
            const u64 elapsed=end-start;
            ++sound_source_frame.calls;
            sound_source_frame.total+=elapsed;
            sound_source_frame.open+=opened-start;
            sound_source_frame.tail+=end-opened;
            if (elapsed>sound_source_frame.worst) {
                sound_source_frame.worst=elapsed;
                sound_source_frame.worst_open=opened-start;
                strncpy_s(sound_source_frame.name,name,_TRUNCATE);
            }
        }
    };
}

extern "C" void xr_sound_source_trace_enable(bool enabled)
{
    sound_source_thread=enabled ? GetCurrentThreadId() : 0;
    ZeroMemory(&sound_source_frame,sizeof(sound_source_frame));
}

extern "C" void xr_sound_source_trace_take(sound_source_trace::Frame* out)
{
    *out=sound_source_frame;
    ZeroMemory(&sound_source_frame,sizeof(sound_source_frame));
}
