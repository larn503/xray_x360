#pragma once

// Count small animated visuals in the R1 render traversal. Hysteresis keeps
// a single bird crossing the screen edge from switching the update policy.
class XrR1PoseLoad {
    unsigned frame_, count_;
    bool active_;
public:
    XrR1PoseLoad() : frame_(~0u), count_(0), active_(false) {}
    bool update(unsigned frame, bool small) {
        if (frame_ != frame) {
            active_ = frame-frame_ == 1u && (count_ >= 24 || (active_ && count_ >= 12));
            count_=0;
            frame_=frame;
        }
        if (small && count_<24) ++count_;
        return active_ && small;
    }
};
