#pragma once

#ifdef _XBOX
// The manual preview title uses a Back tap to advance and a one-second hold
// to exit. A fresh controller sample must see Back released before arming.
class xr_preview_selection_gesture_xbox {
public:
    enum action { none, next_location, quit_title };

    xr_preview_selection_gesture_xbox() : armed(false), down(false), may_advance(false), pressed_at(0) {}

    void reset()
    {
        armed=false;
        down=false;
        may_advance=false;
    }

    action sample(bool connected, bool pressed, bool advance_allowed, unsigned now)
    {
        if (!connected) {
            reset();
            return none;
        }
        if (!pressed) {
            const bool quit=down && now-pressed_at>=exit_hold_ms;
            const bool advance=down && may_advance && advance_allowed;
            down=false;
            armed=true;
            return quit ? quit_title : (advance ? next_location : none);
        }
        if (!armed)
            return none;
        if (!down) {
            down=true;
            may_advance=advance_allowed;
            pressed_at=now;
            return none;
        }
        may_advance=may_advance && advance_allowed;
        if (now-pressed_at<exit_hold_ms)
            return none;
        reset();
        return quit_title;
    }

private:
    static const unsigned exit_hold_ms=1000;
    bool armed, down, may_advance;
    unsigned pressed_at;
};
#endif
