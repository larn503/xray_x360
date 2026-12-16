#pragma once

// An absolute camera animator supplies a world-space view for this frame.
namespace xr_xcell_camera {
struct FrameStamp {
    u32 frame;
    bool valid;
};

inline FrameStamp& stamp()
{
    static FrameStamp value = {0, false};
    return value;
}

inline void mark_absolute(u32 frame)
{
    stamp().frame = frame;
    stamp().valid = true;
}

inline bool absolute(u32 frame)
{
    return stamp().valid && stamp().frame == frame;
}

inline const Fvector& center(u32 frame, const Fvector& actor, const Fvector& view)
{
    return absolute(frame) ? view : actor;
}
}
